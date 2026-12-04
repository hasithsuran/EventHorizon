# Master Control Module

<a href="../../html/index.html">&larr; Back to EventHorizon overview</a>

## Overview

The master control module is the control panel of EventHorizon's Central
Domain Controller (CDC): a Qt Quick (QML) window with the power and channel
switches of the master control ECU, and status LEDs for the control state,
the vehicle controllers and the power supply.

The ECU itself runs headless in
<a href="../../master-control-service/html/index.html">master-control-service</a>,
which owns the register map and the CAN bus. The panel is a client of that
service over ZeroMQ (EvH::Ipc): it shows the state the service publishes, and
sends it commands when a switch is flipped. It has no CAN code and no state of
its own. See
<a href="../../html/md_docs_adr_0012_master_control_service_and_zeromq_ipc.html">ADR 0012</a>.

- **Backend (C++)**: ControlPanel, the IPC client. No UI code.
- **Front end (QML)**: the panel window and a small library of hardware-style
  controls. It only binds to ControlPanel properties and calls its methods.

## Components

| Part | Kind | Role |
|------|------|------|
| ControlPanel | C++ (QML type) | IPC client of master-control-service: mirrors its published state as properties (power, channels, subsystem link states, battery, power source, CAN status, service online) and sends setPower/setChannel commands |
| `qml/Main.qml` | QML | Panel window: layout, labels, footer; binds controls to ControlPanel; maps states to LED colours |
| `EvH.MasterControl.UI` | QML module | Reusable controls in `ui/`: FlipSwitch, ImageToggleSwitch, LedIndicator |

The message format comes from `master-control-api` (`MasterControl/Api.h`), the
service's API library, so the panel and the service always agree on it.

## QML modules

| URI | CMake target | Contents |
|-----|--------------|----------|
| `EvH.MasterControl` | `master-control-module` (executable) | ControlPanel (C++), `Main.qml`, switch images |
| `EvH.MasterControl.UI` | `master-control-module-ui` (static) | FlipSwitch, ImageToggleSwitch, LedIndicator, internal GradientEllipse |

Both modules are compiled with `qmlcachegen` and embedded as resources under
`qrc:/qt/qml/`; the executable has no runtime dependency on files next to it.
`qmllint` runs over both with `cmake --build . --target all_qmllint`.

## Data Flow

```
 master-control-service                                     QML (Main.qml)
 (register map, CAN bus)                                       │       ▲
       │ state (PUB, on change and every 1 s)  setPower()     │       │ property bindings
       ▼                                        setChannel()   │       │ (powerOn, channelStates,
  ┌──────────────┐ ◀─────────────────────────────────────────┘       │  subsystemStates, battery*, powerSource*,
  │ ControlPanel │ ───────────────────────────────────────────────────┘  busOnline, serviceOnline)
  └──────────────┘
       │ setPower / setChannel (PUSH)
       ▼
 master-control-service
```

The controls are *controlled components*: a click emits `toggleRequested(on)`,
ControlPanel sends the command, and the control only moves once the service's
next state confirms it. The panel therefore always shows the service's
register map, also when a register is written over CAN (`0x100`).

If no state arrives for 3 s, `serviceOnline` turns false and the footer shows
"Service offline"; the panel reconnects by itself when the service is back.
Commands sent while the service is down are dropped and logged.

## Status LEDs

master-control-service reports states, not colours (see
<a href="../../html/md_docs_adr_0013_subsystem_states_not_led_colours.html">ADR 0013</a>).
The panel decides what each LED shows, in the `*Color()` functions of
`Main.qml`. ControlPanel exposes the states as the enums `ControlPanel.Subsystem`,
`ControlPanel.LinkState`, `ControlPanel.BatteryLevel` and
`ControlPanel.PowerSourceType`; while the service is offline, every subsystem
and the power source read `Offline`, the battery `Unknown`.

| Group | LED | Off | Green | Amber | Red |
|-------|-----|-----|-------|-------|-----|
| CONTROL | SYS | — | service online | — | service offline |
| CONTROL | CAN | service offline | CAN bus online | — | CAN bus offline |
| CONTROL | PWR | power off (or service offline) | power on | — | — |
| SUBSYSTEMS | REMS, RAD, THRM, ARM, MOB | offline | online | warning | fault |
| POWER | BATT | unknown | normal | low, or power controller warning | critical, or power controller fault |
| POWER | RTG / SOLAR / GEN | not reported | online | warning | fault |

BATT shows the state of charge in % below its label. The power source LED is
labelled after the reported type (RTG, SOLAR, or GEN while unknown) and shows
its output in W.

## Running and logging

Start the service first (`scripts/services.sh start`), then the panel, alone or
through the compositor. The panel has no CAN options: the CAN interface is a
master-control-service option.

Logs go to `~/.local/state/EventHorizon/logs/master-control-module.log`. Each
state change is logged at debug level, a lost service as a warning.

## Compositor integration

The compositor tiles this window by its Wayland app_id, which Qt derives from
the executable name (`master-control-module`). Do not set an organization
domain or desktop file name in `main.cpp`, as either changes the app_id. The
window has a fixed width of 280 px and no height limits, so the compositor can
size it to the full column height.

## Qt version support

Qt 6.4 (Debian 12 dev container) through current Qt 6. Version-sensitive
choices:

- QML module resources use an explicit `RESOURCE_PREFIX /qt/qml`, and
  `main.cpp` adds `qrc:/qt/qml` to the import path (default only from Qt 6.5).
- Gradient ellipses are drawn with `Canvas` rather than `Shape`: antialiased
  Shapes need either the curve renderer (Qt 6.6+) or multisampling, which is
  unavailable with Mesa llvmpipe inside the compositor.

## See Also

- <a href="../../html/index.html">EventHorizon system architecture</a>
