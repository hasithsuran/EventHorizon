# EventHorizon — Dev Environment Setup

## Prerequisites

- Linux host (e.g. Fedora) with Docker or Podman
- VS Code with the Dev Containers extension
- This repository cloned locally

Everything else (compilers, Qt, spdlog, ZeroMQ, CAN tools) is in the dev
container image, [.devcontainer/Containerfile](.devcontainer/Containerfile).

---

## Host Setup (run after each reboot)

```bash
./host_setup.sh
```

It only allows the container to open windows on the host's X11 display
(`xhost +local:docker`).

CAN needs **no host setup**. The CAN bus (`vcan0`) is created *inside* the
container, in the container's own network namespace. Modules and services in
the container share it, and the host can neither see it nor send to it. The
host kernel loads the `vcan` module on demand the first time the container
creates the interface.

If an earlier setup made `vcan0` persistent on the host, it is no longer used
and can be removed:

```bash
sudo rm -f /etc/modules-load.d/vcan.conf \
           /etc/systemd/network/10-vcan0.netdev /etc/systemd/network/10-vcan0.network
sudo ip link delete vcan0 2>/dev/null || true
```

---

## devcontainer.json

```json
"runArgs": [
    "--privileged",
    "--env=DISPLAY",
    "--volume=/tmp/.X11-unix:/tmp/.X11-unix"
],
"postStartCommand": "bash scripts/setup-vcan.sh"
```

- **No `--network=host`.** The container keeps its own network namespace,
  which is what keeps `vcan0` and the ZeroMQ endpoints inside it. VS Code
  forwards ports (e.g. `docs-serve` on 8080) on its own.
- **`--privileged`** gives the container `CAP_NET_ADMIN`, which
  `postStartCommand` needs to create `vcan0` on every container start.

After any change to `devcontainer.json`:
`Ctrl+Shift+P` → **Dev Containers: Rebuild Container**

---

## Build (inside the container)

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

---

## Run and Test (inside the container)

```bash
scripts/services.sh start                  # master-control-service, in the background
./build/apps/compositor/compositor         # the apps, in the compositor window
```

Talk to master-control-service over CAN from a second terminal in the
container:

```bash
candump vcan0                              # watch all traffic
cansend vcan0 705#02                       # mobility controller reports a fault: MOB turns red,
                                           #   and goes dark 3 s later (no further heartbeat)
cansend vcan0 100#10.01                    # power on: the POWER switch and the PWR LED turn on
cansend vcan0 101#10                       # read the power switch: answered on 0x102 [10 01]
```

Flipping a switch on the panel shows up in `candump` as a `0x200` broadcast.

```bash
scripts/services.sh status                 # is it running?
scripts/services.sh stop                   # stop all services
```

Logs: `~/.local/state/EventHorizon/logs/<app or service>.log`.

---

## Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| Panel shows "Service offline" | master-control-service not running | `scripts/services.sh start` |
| `master-control-service: not built` | Binary missing | `cmake --build build` |
| `master-control-service: failed to start` | Already running elsewhere, or crashed | `scripts/services.sh status`; see `/tmp/eventhorizon-<uid>/master-control-service.out` and its log |
| Panel shows "CAN vcan0 offline" | `vcan0` missing in the container | `scripts/setup-vcan.sh`; the service picks it up within 5 s |
| `RTNETLINK answers: Operation not permitted` | Container lacks `CAP_NET_ADMIN` | Keep `--privileged` in `runArgs`, rebuild the container |
| Windows do not open | X11 access not granted | Run `./host_setup.sh` on the host |
