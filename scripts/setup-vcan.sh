#!/usr/bin/env bash
# Creates the virtual CAN interface inside the dev container (idempotent).
#
# The container has its own network namespace, so vcan0 exists only inside it:
# modules and services in the container share it, the host cannot see it.
# The host kernel loads the vcan module on demand; nothing is set up on the host.
#
# Run automatically on container start (devcontainer.json postStartCommand)
# and by scripts/services.sh start. Needs CAP_NET_ADMIN (the container runs
# privileged).
#
# Usage: scripts/setup-vcan.sh [interface]   (default: vcan0)

set -euo pipefail

IFACE="${1:-vcan0}"

if ! ip link show "$IFACE" &>/dev/null; then
    ip link add dev "$IFACE" type vcan
fi
ip link set up "$IFACE"

echo "$IFACE is up and running!"
