# master-control-service

<a href="../../html/index.html">&larr; Back to EventHorizon overview</a>

## Overview

master-control-service is the headless master control ECU, part of the
Central Domain Controller (CDC). It owns the ECU register space, serves the
register protocol on the CAN bus (`vcan0`), monitors the vehicle controllers
by their CAN heartbeats and the battery and power source through the power
controller, and offers a small IPC interface over
ZeroMQ to any client (today the master-control-module panel). It has no UI and
knows nothing about how its clients present its state: it reports states such
as `online`, `fault` or `low`, never colours or LEDs. See
<a href="../../html/md_docs_adr_0013_subsystem_states_not_led_colours.html">ADR 0013</a>.

The CAN bus and the IPC endpoints exist only inside the dev container: the
container has its own network namespace, `vcan0` is created in it, and the
endpoints are abstract Unix sockets in it. See
<a href="../../html/md_docs_adr_0011_can_inside_the_dev_container.html">ADR 0011</a> and
<a href="../../html/md_docs_adr_0012_master_control_service_and_zeromq_ipc.html">ADR 0012</a>.

## Components

| Part | Role |
|------|------|
| RegisterMap | Data model for the 8-bit register space (power and channel switches); emits a change signal only when a value actually changes |
| SubsystemMonitor | Tracks each controller's link state (`offline`/`online`/`warning`/`fault`) from its heartbeat, the battery level and charge from the battery status, and the power source type, state and output from the power source status; times all of them out after 3 s |
| CanBus | Non-blocking SocketCAN wrapper: sends raw frames and emits received frames, errors and open/closed state |
| MasterControlService | Owns CanBus, RegisterMap and SubsystemMonitor; answers CAN register writes and reads, applies client commands, publishes the system state; retries the CAN interface every 5 s while it is missing |
| Protocol.h | CAN IDs, register addresses, node IDs, heartbeat health values and timeout |
| `main.cpp` | Logging session, `--can-interface` option, clean shutdown on SIGTERM/SIGINT |
| `api/` (`master-control-api`) | The IPC interface, linked by the service and its clients: endpoints, topics, JSON encoding (`MasterControl/Api.h`) |

## Data Flow

```
  CAN bus (vcan0, inside the container)          clients (e.g. master-control-module)
        │      ▲                                       │ PUSH            ▲ SUB
 0x100  │      │ 0x102 read response                   │ setPower        │ state (on change
 0x101  │      │ 0x200 switch broadcast                │ setChannel      │  and every 1 s)
 0x30x  │      │                                       ▼                 │
 0x7xx  ▼      │                    ┌──────────────────────┐   ipc://@eventhorizon/
  ┌─────────┐  │                    │                      │   master-control-service/
  │ CanBus  │──┘ ◀───────────────── │ MasterControlService │   {command, state}
  │         │ ──────────────────▶   │                      │
  └─────────┘   frameReceived()     └──────────────────────┘
                                      │      ▲          │ ▲
                              write() │      │          │ │ changed()
                                      ▼      │          ▼ │
                            ┌─────────────┐  │  ┌──────────────────┐
                            │ RegisterMap │──┘  │ SubsystemMonitor │
                            └─────────────┘     └──────────────────┘
                              registerChanged()   handleFrame(0x300, 0x301, 0x7xx)
```

- **CAN 0x100 [reg, value]**: any node writes a register.
- **CAN 0x101 [reg]**: any node reads a register; answered on **0x102 [reg, value]**.
- **CAN 0x700 + node ID [health]**: a controller's heartbeat, expected every
  second. Health 0 is `online`, 1 `warning`, 2 or more `fault`; no heartbeat
  for 3 s is `offline`. Node IDs 0x01–0x06: REMS, RAD, thermal, arm,
  mobility (rocker-bogie motors), power.
- **CAN 0x300 [charge %]**: the power controller's battery status. Level
  `critical` below 10 %, `low` below 30 %, `normal` otherwise; `unknown` when
  none arrived for 3 s.
- **CAN 0x301 [type, health, output W (uint16 LE)]**: the power controller's
  report on the primary power source (type 1 RTG, 2 solar array). The
  source has no controller of its own, as on Curiosity: the power controller
  measures it and judges its health. `unknown`/`offline` when none arrived
  for 3 s.
- **IPC `setPower` / `setChannel`**: a client sets a switch. The service
  writes the register and broadcasts it on **CAN 0x200 [reg, value]**.
- **IPC `state`**: after every register, subsystem, battery, power source or bus change,
  and at least every second, the full `SystemState` is published. The
  periodic message lets a client that starts later get the state, and lets
  it notice when the service is gone (no state for 3 s).

The wire formats are in the project README (CAN) and in `MasterControl/Api.h`
(IPC).

## IPC Interface

| Channel | Pattern | Topic | Payload |
|---|---|---|---|
| `state` | service PUB → clients SUB | `state` | `{"powerOn": bool, "channels": [4 × bool], "subsystems": {"rems" … "power": "offline"\|"online"\|"warning"\|"fault"}, "battery": {"level": "unknown"\|"normal"\|"low"\|"critical", "charge": 0–100 or null}, "powerSource": {"type": "unknown"\|"rtg"\|"solar", "state": "offline"\|"online"\|"warning"\|"fault", "output": W or null}, "busOnline": bool, "canInterface": "vcan0"}` |
| `command` | clients PUSH → service PULL | `setPower` | `{"on": bool}` |
| `command` | clients PUSH → service PULL | `setChannel` | `{"index": 0–3, "on": bool}` |

Endpoints are `ipc://@eventhorizon/master-control-service/<channel>`
(EvH::Ipc::endpoint()). Unknown topics and malformed payloads are logged and
ignored.

## Running

```bash
scripts/services.sh start     # with every other service, in the background
scripts/services.sh status
scripts/services.sh stop      # SIGTERM: the service leaves its event loop and flushes its log

./build/services/master-control-service/master-control-service --can-interface vcan0   # in the foreground
```

| Option | Default | Meaning |
|--------|---------|---------|
| `--can-interface <name>` | `vcan0` | SocketCAN interface. If it is missing, the service runs anyway, reports `busOnline: false` and retries every 5 s |

Only one instance can run: a second one cannot bind the endpoints and exits
with an error. Logs go to `~/.local/state/EventHorizon/logs/master-control-service.log`
(see the logging library). Every received CAN frame is logged at trace level
(`SPDLOG_LEVEL=master-control-service=trace`), every IPC command at debug level.

## Known Limitations

- The register map is in memory only: it starts at zero on every start.
- The node list is fixed at build time (Protocol.h, `Api::Subsystem`): a new
  controller needs a new node ID there and a new key in the state.
- The service does not send a heartbeat of its own, so the other controllers
  cannot tell whether the master control unit is alive.
- One CAN interface; no CAN FD or extended register protocol.
- The panel's commands are not acknowledged individually: the panel sees their
  effect in the next state, and a command sent while the service is down is
  dropped (and logged by the panel).
