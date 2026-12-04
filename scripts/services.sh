#!/usr/bin/env bash
# Launch control for EventHorizon's background services.
#
# Usage: scripts/services.sh {start|stop|restart|status} [service...]
#
# Without service names, acts on every service in SERVICES below. "start"
# first makes sure vcan0 exists (scripts/setup-vcan.sh), then starts each
# service that is not already running, in the background.
#
# Each service writes its own log through EvH::Logging
# (~/.local/state/EventHorizon/logs/<service>.log, or $EVH_LOG_DIR). Its raw
# terminal output, which only adds what was printed outside the logger
# (e.g. a crash), goes to $RUN_DIR/<service>.out.
#
# Environment:
#   EVH_BUILD_DIR  build directory holding the binaries (default: <repo>/build)
#   EVH_RUN_DIR    PID files and terminal output (default: /tmp/eventhorizon-<uid>)

set -euo pipefail

# Every background service, in start order. Add new services here.
SERVICES=(
    master-control-service
)

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${EVH_BUILD_DIR:-$REPO_DIR/build}"
RUN_DIR="${EVH_RUN_DIR:-/tmp/eventhorizon-$(id -u)}"
STOP_TIMEOUT_S=5

binary_of() { echo "$BUILD_DIR/services/$1/$1"; }
pidfile_of() { echo "$RUN_DIR/$1.pid"; }

# Prints the PID of a running service; fails if it is not running.
running_pid() {
    local pidfile pid
    pidfile="$(pidfile_of "$1")"
    [[ -f "$pidfile" ]] || return 1
    pid="$(<"$pidfile")"
    # Running, and really this service (not a reused PID)
    if kill -0 "$pid" 2>/dev/null && [[ "$(cat "/proc/$pid/comm" 2>/dev/null)" == "${1:0:15}" ]]; then
        echo "$pid"
        return 0
    fi
    rm -f "$pidfile" # stale
    return 1
}

start_service() {
    local name="$1" binary pid
    binary="$(binary_of "$name")"
    if pid="$(running_pid "$name")"; then
        echo "$name: already running (pid $pid)"
        return 0
    fi
    if [[ ! -x "$binary" ]]; then
        echo "$name: not built ($binary missing); run: cmake --build $BUILD_DIR" >&2
        return 1
    fi

    setsid "$binary" >"$RUN_DIR/$name.out" 2>&1 </dev/null &
    pid=$!
    echo "$pid" >"$(pidfile_of "$name")"

    # A service that cannot start (e.g. endpoints in use) exits at once
    sleep 0.3
    if ! kill -0 "$pid" 2>/dev/null; then
        rm -f "$(pidfile_of "$name")"
        echo "$name: failed to start; see $RUN_DIR/$name.out" >&2
        return 1
    fi
    echo "$name: started (pid $pid)"
}

stop_service() {
    local name="$1" pid waited=0
    if ! pid="$(running_pid "$name")"; then
        echo "$name: not running"
        return 0
    fi
    kill -TERM "$pid"
    while kill -0 "$pid" 2>/dev/null; do
        if ((waited >= STOP_TIMEOUT_S * 10)); then
            echo "$name: did not stop in ${STOP_TIMEOUT_S} s; killing"
            kill -KILL "$pid" 2>/dev/null || true
            break
        fi
        sleep 0.1
        waited=$((waited + 1))
    done
    rm -f "$(pidfile_of "$name")"
    echo "$name: stopped"
}

status_service() {
    local name="$1" pid
    if pid="$(running_pid "$name")"; then
        echo "$name: running (pid $pid)"
    else
        echo "$name: stopped"
        return 3
    fi
}

usage() {
    echo "Usage: $0 {start|stop|restart|status} [service...]"
    echo "Services: ${SERVICES[*]}"
}

main() {
    local command="${1:-}"
    [[ -n "$command" ]] || { usage >&2; exit 2; }
    shift

    local targets=("$@")
    ((${#targets[@]})) || targets=("${SERVICES[@]}")
    for name in "${targets[@]}"; do
        [[ " ${SERVICES[*]} " == *" $name "* ]] || { echo "Unknown service: $name" >&2; usage >&2; exit 2; }
    done

    mkdir -p "$RUN_DIR"
    local status=0
    case "$command" in
    start)
        "$REPO_DIR/scripts/setup-vcan.sh" >/dev/null
        for name in "${targets[@]}"; do start_service "$name" || status=1; done
        ;;
    stop)
        # Reverse order: later services may depend on earlier ones
        for ((i = ${#targets[@]} - 1; i >= 0; i--)); do stop_service "${targets[i]}"; done
        ;;
    restart)
        for ((i = ${#targets[@]} - 1; i >= 0; i--)); do stop_service "${targets[i]}"; done
        "$REPO_DIR/scripts/setup-vcan.sh" >/dev/null
        for name in "${targets[@]}"; do start_service "$name" || status=1; done
        ;;
    status)
        for name in "${targets[@]}"; do status_service "$name" || status=3; done
        ;;
    -h | --help | help) usage ;;
    *)
        usage >&2
        exit 2
        ;;
    esac
    exit "$status"
}

main "$@"
