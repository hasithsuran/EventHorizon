# EventHorizon

---

## Preview

<table>
<tr>
<td valign="top" width="60%">

A compact, dark-themed desktop control panel built with Qt6. Designed for embedded and ECU test environments where you need a clean, hardware-feel interface to monitor channel states and drive outputs from a PC.

**Features:**
- **Power flip switch** — animated side-to-side toggle with ON/OFF labels
- **4 channel bat switches** — image-based toggle switches with per-channel labels
- **Status LEDs** — control state (SYS, CAN, PWR), link state of the vehicle controllers
  (REMS, RAD, THRM, ARM, MOB) and power (BATT, and RTG or SOLAR for the power source), with
  glow rendering in green, amber and red
- **Dark gradient UI** — no-chrome window with a brushed steel aesthetic
- Smooth switch animations with 150 ms easing
- CAN bus integration — controllers monitored by heartbeat, switch states broadcast on change

</td>
<td valign="top" width="40%">

<img src="resources/mainwindow.png"/>

</td>
</tr>
</table>

---

## Requirements

- Qt 6.4 or later (Qml, Quick for master-control-module and SimFy; OpenGL for SimFy; WaylandCompositor for compositor)
- CMake 3.20+
- spdlog 1.10+ (logging, all apps and services)
- ZeroMQ: libzmq 4.3+ and cppzmq 4.9+ (messaging between apps and services)
- C++17
- Linux kernel with SocketCAN (`vcan` module; the kernel loads it on demand)

Everything builds and runs in the dev container (`.devcontainer/`), which has all of these.
The only host setup is `./host_setup.sh` (X11 access for the windows); see [setup-guide.md](setup-guide.md).

---

## Build project

```bash
cmake -S . -B build
cmake --build build
```

## Run

Start the background services first, then the apps:

```bash
scripts/services.sh start                                 # master-control-service (creates vcan0 if needed)
./build/apps/compositor/compositor                        # both apps side by side in one window
./build/apps/master-control-module/master-control-module  # or each app on its own
./build/apps/SimFy/SimFy
scripts/services.sh status                                # or: stop, restart
```

master-control-service owns the CAN bus and the register map; the master-control-module panel
shows and changes its state over ZeroMQ, and shows "Service offline" while it is not running.

## Logging

Every app logs to the terminal and to `~/.local/state/EventHorizon/logs/<app>.log`
(rotated at 10 MiB, 5 files kept), each line tagged with the app name:

```
14:03:07.530 ERROR    [master-control-module] CAN interface not found (vcan0): No such device  (ControlPanel.cpp:47)
```

```bash
SPDLOG_LEVEL=debug ./build/apps/compositor/compositor     # all apps: trace, debug, info, warning, error, critical
SPDLOG_LEVEL=SimFy=trace ./build/apps/compositor/compositor  # one app
EVH_LOG_DIR=/tmp/evh-logs ./build/apps/SimFy/SimFy          # other log directory
```

See [libs/logging/docs/architecture.md](libs/logging/docs/architecture.md).
---

## Build documentation

```bash
cmake --build build --target docs
```

Changes are listed in [CHANGELOG.md](CHANGELOG.md); the reasons behind significant design
decisions are recorded as Architecture Decision Records in [docs/adr](docs/adr/README.md).

---

## Code formatting

Code style is defined in [`.clang-format`](.clang-format) (WebKit/Qt-based, 4-space indent, 100 columns).

```bash
cmake --build build --target format         # reformat all sources in place
cmake --build build --target format-check   # check only; fails if anything is unformatted
```

In the dev container, VS Code formats C/C++ files on save. [`.editorconfig`](.editorconfig) sets basic
whitespace rules (spaces, LF line endings, final newline) for all other files.

---

## Versioning

EventHorizon follows [Semantic Versioning](https://semver.org) and is in initial development
(0.x): minor releases may contain breaking changes, patch releases contain fixes only. All apps
share one version, set only in the root [`CMakeLists.txt`](CMakeLists.txt):

```cmake
project(EventHorizon VERSION 0.1.0 LANGUAGES CXX)
```

To release:

1. Set the new version on that line.
2. In [CHANGELOG.md](CHANGELOG.md), move the `[Unreleased]` entries under `[X.Y.Z] - YYYY-MM-DD`.
3. Commit, then tag the commit `vX.Y.Z`.

1.0.0 will be declared once the CAN protocol and the Python rover API are stable. The reasoning
is in [ADR 0009](docs/adr/0009-semantic-versioning.md).

---

## CAN Protocol

master-control-service serves a simple register-based protocol over SocketCAN. The bus
(`vcan0`) exists only inside the dev container: modules and services there share it, the host
cannot see it.

### CAN IDs

| CAN ID  | Direction           | Purpose                        |
|---------|---------------------|--------------------------------|
| `0x100` | any node → service  | Write register                 |
| `0x101` | any node → service  | Read register request          |
| `0x102` | service → all nodes | Read register response         |
| `0x200` | service → all nodes | Switch state broadcast         |
| `0x300` | power controller → all nodes | Battery status        |
| `0x301` | power controller → all nodes | Power source status   |
| `0x701`–`0x706` | controller → all nodes | Heartbeat (`0x700` + node ID) |

### Message Format

**Write register (`0x100`):**
```
Byte 0 — register address
Byte 1 — value
```

**Read request (`0x101`):**
```
Byte 0 — register address
```

**Read response (`0x102`):**
```
Byte 0 — register address
Byte 1 — value
```

**Switch broadcast (`0x200`):**
```
Byte 0 — register address (0x10–0x14)
Byte 1 — new value (0=Off, 1=On)
```

**Battery status (`0x300`):**
```
Byte 0 — state of charge in % (0–100)
```

**Power source status (`0x301`):**
```
Byte 0    — source type (1=RTG, e.g. an MMRTG; 2=Solar array; anything else = unknown)
Byte 1    — health (0=OK, 1=Warning, 2 or more=Fault)
Bytes 2–3 — electrical output in W, unsigned 16-bit, little-endian
```

**Heartbeat (`0x700` + node ID):**
```
Byte 0 — health (0=OK, 1=Warning, 2 or more=Fault; no byte = OK)
```

Every controller sends a heartbeat every second. master-control-service reports a controller
whose last heartbeat is older than 3 s as `offline`; the same applies to the battery and power
source status (`unknown`). The battery level is `critical` below 10 %, `low` below 30 %,
`normal` otherwise.

The power source (RTG or solar array) and the batteries have no controller of their own: as on
Curiosity, the power controller measures them and reports both. It decides the source's health,
e.g. a warning when the output no longer covers the load.

### Node IDs

| Node ID | Heartbeat ID | Controller                              | Reported as |
|---------|--------------|-----------------------------------------|-------------|
| `0x01`  | `0x701`      | REMS weather station                    | `rems`      |
| `0x02`  | `0x702`      | RAD radiation detector                  | `rad`       |
| `0x03`  | `0x703`      | Thermal controller                      | `thermal`   |
| `0x04`  | `0x704`      | Robotic arm controller                  | `arm`       |
| `0x05`  | `0x705`      | Rocker-bogie motor controller           | `mobility`  |
| `0x06`  | `0x706`      | Power controller (sends `0x300`, `0x301`) | `power`   |

### Register Map

| Register | Description          | Access | Values                              |
|----------|----------------------|--------|-------------------------------------|
| `0x10`   | Power switch state   | R      | 0=Off  1=On                         |
| `0x11`   | CH1 switch state     | R      | 0=Off  1=On                         |
| `0x12`   | CH2 switch state     | R      | 0=Off  1=On                         |
| `0x13`   | CH3 switch state     | R      | 0=Off  1=On                         |
| `0x14`   | CH4 switch state     | R      | 0=Off  1=On                         |

---

## Virtual CAN (inside the container)

`vcan0` is created when the dev container starts (`postStartCommand`, running
[scripts/setup-vcan.sh](scripts/setup-vcan.sh)), and again by `scripts/services.sh start` if it is
missing. To create it by hand:

```bash
scripts/setup-vcan.sh
```

---

## CAN Commands (inside the container)

Run these in a terminal inside the dev container, with `scripts/services.sh start` done.

### Monitor all CAN traffic

```bash
candump vcan0
```

### Simulate controllers

Heartbeats must repeat, or the controller drops back to offline after 3 s:

```bash
# REMS OK, thermal controller warning, mobility fault, power controller OK at 22 % charge,
# with an RTG producing 98 W (0x0062)
while true; do
    cansend vcan0 701#00
    cansend vcan0 703#01
    cansend vcan0 705#02
    cansend vcan0 706#00
    cansend vcan0 300#16
    cansend vcan0 301#01.00.62.00
    sleep 1
done
```

On the panel, REMS turns green, THRM amber, MOB red, BATT amber (low, 22 %) and RTG green
(98 W). Stop the loop and they go dark again after 3 s.

### Set the power switch over CAN

```bash
cansend vcan0 100#10.01
```

### Read switch states

```bash
# Power switch
cansend vcan0 101#10

# CH1
cansend vcan0 101#11

# CH2
cansend vcan0 101#12

# CH3
cansend vcan0 101#13

# CH4
cansend vcan0 101#14
```

Watch the response in a second terminal:

```bash
candump vcan0 | grep " 102"
```

### Simulate a switch broadcast (for testing)

Other nodes on the bus see these frames; master-control-service itself ignores them (it only
sends 0x200).

```bash
# Simulate power switch turned on
cansend vcan0 200#10.01

# Simulate CH3 turned off
cansend vcan0 200#13.00
```

---

## Project Structure

```
apps/
├── compositor/                — Wayland compositor hosting the apps
├── master-control-module/     — control panel UI (QML), a client of master-control-service
└── SimFy/                     — 3D world simulator
services/
└── master-control-service/    — headless master control ECU
    ├── include/, src/         — CanBus, RegisterMap, SubsystemMonitor, Protocol.h (CAN), MasterControlService
    └── api/                   — master-control-api: IPC endpoints and JSON messages (shared with the panel)
libs/
├── ipc/                       — EvH::Ipc: ZeroMQ sockets in the Qt event loop
└── logging/                   — EvH::Logging: spdlog, one tagged logger per app/service
scripts/
├── services.sh                — start | stop | restart | status of the background services
└── setup-vcan.sh              — creates vcan0 inside the container
```

Each component's design is in its `docs/architecture.md`, for example
[services/master-control-service/docs/architecture.md](services/master-control-service/docs/architecture.md).

---

## License

MIT
