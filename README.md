# EventHorizon

A compact, dark-themed desktop control panel built with Qt6. Designed for embedded and ECU test environments where you need a clean, hardware-feel interface to monitor channel states and drive outputs from a PC.

---

## Preview

<p align="center">
  <img src="resources/mainwindow.png" width="90%" alt="Master control module main window"/>
</p>

**Features:**
- **Power flip switch** — animated side-to-side toggle with ON/OFF labels
- **4 channel bat switches** — image-based toggle switches with per-channel labels
- **4 LED indicators** — L1–L4 with full glow rendering in green, amber, and red
- **Dark gradient UI** — no-chrome window with a brushed steel aesthetic
- Smooth switch animations with 150 ms easing
- CAN bus integration — LEDs driven by register writes, switch states broadcast on change

---

## Requirements

- Qt 6.4 or later (Qml, Quick for master-control-module and SimFy; OpenGL for SimFy; WaylandCompositor for compositor)
- CMake 3.20+
- spdlog 1.10+ (logging, all apps)
- C++17
- Linux kernel with SocketCAN (`vcan` module)

---

## Build project

```bash
cmake -S . -B build
cmake --build build
```

### SimFy GPU profiling build

The CMake option `SIMFY_GPU_PROFILER` (off by default) builds SimFy with a
GPU profiler that logs the GPU time of each render pass once per second. It
does not choose the build type, so set `Release` as well for meaningful
numbers:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DSIMFY_GPU_PROFILER=ON
cmake --build build
./build/apps/SimFy/SimFy
```

```
INFO     [SimFy] GPU ms/frame over 43 frames, 42.3 fps: total 0.31, shadow depth 0.00 (ran 0x), dust shadow 0.03, terrain 0.06, rover 0.01, dust 0.21
```

Both values are cached in `build/CMakeCache.txt`; reconfigure with
`-DSIMFY_GPU_PROFILER=OFF` to build without the profiler again. See
[apps/SimFy/docs/architecture.md](apps/SimFy/docs/architecture.md#measuring-gpu-time).

## Run

```bash
./build/apps/compositor/compositor                        # both apps side by side in one window
./build/apps/master-control-module/master-control-module  # or each app on its own
./build/apps/SimFy/SimFy
```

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

All communication uses a simple register-based protocol over SocketCAN.

### CAN IDs

| CAN ID  | Direction           | Purpose                        |
|---------|---------------------|--------------------------------|
| `0x100` | host → EventHorizon | Write register                 |
| `0x101` | host → EventHorizon | Read register request          |
| `0x102` | EventHorizon → host | Read register response         |
| `0x200` | EventHorizon → host | Switch state broadcast         |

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

### Register Map

| Register | Description          | Access | Values                              |
|----------|----------------------|--------|-------------------------------------|
| `0x00`   | LED L1 color         | R/W    | 0=Off  1=Green  2=Amber  3=Red      |
| `0x01`   | LED L2 color         | R/W    | 0=Off  1=Green  2=Amber  3=Red      |
| `0x02`   | LED L3 color         | R/W    | 0=Off  1=Green  2=Amber  3=Red      |
| `0x03`   | LED L4 color         | R/W    | 0=Off  1=Green  2=Amber  3=Red      |
| `0x10`   | Power switch state   | R      | 0=Off  1=On                         |
| `0x11`   | CH1 switch state     | R      | 0=Off  1=On                         |
| `0x12`   | CH2 switch state     | R      | 0=Off  1=On                         |
| `0x13`   | CH3 switch state     | R      | 0=Off  1=On                         |
| `0x14`   | CH4 switch state     | R      | 0=Off  1=On                         |

---

## Virtual CAN Setup (host)

Run once after boot:

```bash
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set up vcan0
```

---

## Host Commands

### Monitor all CAN traffic

```bash
candump vcan0
```

### Set LED colors

```bash
# L1 green
cansend vcan0 100#00.01

# L2 amber
cansend vcan0 100#01.02

# L3 red
cansend vcan0 100#02.03

# L4 off
cansend vcan0 100#03.00
```

### Turn all LEDs off

```bash
cansend vcan0 100#00.00
cansend vcan0 100#01.00
cansend vcan0 100#02.00
cansend vcan0 100#03.00
```

### Read LED state

```bash
# Request L1 color — response arrives on 0x102
cansend vcan0 101#00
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

```bash
# Simulate power switch turned on
cansend vcan0 200#10.01

# Simulate CH3 turned off
cansend vcan0 200#13.00
```

---

## Project Structure

```
apps/master-control-module/
├── CMakeLists.txt
├── include/
│   ├── CanBus.h               — SocketCAN integration (QSocketNotifier)
│   ├── ControlPanel.h         — controller exposed to QML (owns CanBus + RegisterMap)
│   ├── Protocol.h             — CAN IDs and register addresses
│   └── RegisterMap.h          — virtual register map
├── src/                       — implementations + main.cpp
├── qml/
│   └── Main.qml               — control panel window
├── ui/                        — QML module EvH.MasterControl.UI
│   ├── FlipSwitch.qml         — animated horizontal flip switch
│   ├── ImageToggleSwitch.qml  — PNG-based bat switch
│   └── LedIndicator.qml       — glowing LED bulb
└── assets/                    — switch images
```

See [apps/master-control-module/docs/architecture.md](apps/master-control-module/docs/architecture.md) for the design.

---

## License

MIT
