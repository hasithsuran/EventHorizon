# ADR 0011: Keep the CAN bus inside the dev container

- **Status:** Accepted
- **Date:** 2026-12-03

## Context

The first setup exposed CAN across the container boundary. The host created
`vcan0` (`modprobe vcan`, `ip link add`, optionally made persistent with
systemd-networkd), and the dev container ran with `--network=host` to share it.
The idea was to send frames from the host (`cansend` on the host) to set and
read registers of master-control-module in the container.

That is no longer wanted. All CAN traffic is between modules and services that
run in the same container; the host should not be part of the bus. The host
setup was also a burden: root commands after every reboot, or persistent
network configuration on the developer's machine.

## Decision

- The dev container gets **its own network namespace**: `--network=host` is
  removed from `devcontainer.json`.
- **`vcan0` is created inside the container**, on every container start, by
  `scripts/setup-vcan.sh` (`postStartCommand`). The script is idempotent, and
  `scripts/services.sh start` runs it too.
- **No CAN setup on the host.** The host kernel loads the `vcan` module on
  demand when the container creates the interface (tested on Fedora, kernel
  6.19, rootless Podman with `CAP_NET_ADMIN`). `host_setup.sh` keeps only the
  X11 access the GUI needs.
- `--privileged` stays, for `CAP_NET_ADMIN` and to keep debugging and devices
  working as before.

## Consequences

- The bus is private to the container: every module and service in it shares
  `vcan0`, the host cannot see or inject frames, and two containers each have
  their own bus.
- Host setup is one command (`./host_setup.sh`), and no root.
- CAN tools (`candump`, `cansend`) are used from a terminal in the container.
- Without host networking, services listening on ports are reached through
  VS Code's port forwarding (e.g. `docs-serve`), not directly.
- Hardware CAN adapters on the host (e.g. a USB-CAN dongle as `can0`) are not
  visible in the container. Real hardware would need a new decision (moving
  the interface into the container's namespace, or a gateway).

## Alternatives considered

- **Keep `--network=host`, and do not send from the host.** Nothing would
  prevent host traffic, the host setup would remain, and every container would
  share one bus.
- **`vxcan` pair or `cangw` between host and container.** The way to bridge a
  container bus to the host, which is exactly what is no longer wanted.
- **Create `vcan0` from the services themselves.** Every service would need
  `CAP_NET_ADMIN` and duplicate the setup; one script at container start is
  simpler.
