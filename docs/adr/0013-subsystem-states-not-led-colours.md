# ADR 0013: master-control-service reports subsystem states, the panel responsible for various visualizations

- **Status:** Accepted
- **Date:** 2026-12-04

## Context

master-control-service (ADR 0012) carried four LED registers (`0x00`–`0x03`)
that held colours (`0=Off 1=Green 2=Amber 3=Red`), and its IPC state passed
them on as `"leds": [0–3, …]` with an `Api::LedColor` enum. Any CAN node could
paint a panel LED, and the service knew how its one client draws things. A
service should not know that a front end exists: other clients (a Python
rover API, a logger, another UI) want to know *what* is wrong, not which
colour to show.

The LEDs also had no defined meaning. What clients need is the state of the
vehicle: whether the other controllers (REMS weather station, RAD radiation
detector, thermal controller, robotic arm, rocker-bogie motor controller) are
alive, the battery, and the primary power source (an MMRTG on Curiosity, a
solar array on other rovers).

## Decision

- **The service reports states, never presentation.** The LED registers,
  `Api::LedColor` and `"leds"` are removed. `Api::PanelState` becomes
  `Api::SystemState` and carries:
  - `subsystems`: an `Api::LinkState` (`offline`, `online`, `warning`,
    `fault`) per `Api::Subsystem` (`rems`, `rad`, `thermal`, `arm`,
    `mobility`, `power`);
  - `battery`: an `Api::BatteryLevel` (`unknown`, `normal`, `low`,
    `critical`) and the charge in %;
  - `powerSource`: an `Api::PowerSourceType` (`unknown`, `rtg`, `solar`),
    its `LinkState` and its output in W.
  States are JSON strings, so the payload reads on its own.
- **Controllers announce themselves with CAN heartbeats**, as the vehicle
  bus is where ECUs talk to each other (ADR 0012): `0x700 + node ID` with a
  health byte (0 OK, 1 warning, 2+ fault), every second. Node IDs 0x01–0x06
  follow the subsystem order. A node silent for 3 s is `offline`. A new
  `SubsystemMonitor` in the service does this.
- **One power controller reports the whole power system.** As on Curiosity,
  the batteries and the generator (MMRTG) or solar array are passive: they
  have sensors but no processor, and the power electronics measure and
  report them. So the power controller (node 0x06) is the only power node.
  Besides its heartbeat it sends the battery status on `0x300 [charge %]`
  (level: critical < 10 %, low < 30 %) and the power source status on
  `0x301 [type, health, output W]`, where it judges the source's health
  itself (e.g. warning when the output no longer covers the load). Both time
  out like heartbeats.
- **Presentation is up to each client.**

## Consequences

- The service API describes the vehicle and can serve any client; a
  different front end can show the same states differently without a service
  change.
- **Breaking change on CAN**: registers `0x00`–`0x03` are gone, so
  `cansend vcan0 100#00.03` no longer lights anything. Tests and scripts
  simulate controllers with heartbeats instead, which must repeat (a single
  frame shows the controller for 3 s).
- The node list is compiled in. Adding a controller means a new node ID, an
  `Api::Subsystem` value and its presentation in the panel.
- The same panel and service fit an MMRTG rover (Curiosity, Perseverance)
  and a solar one (Spirit, Opportunity): only the source type in `0x301`
  differs.
- Until a power controller service exists, its frames are simulated with
  `cansend`.

## Alternatives considered

- **Keep colour registers, give them fixed meanings.** Smallest change, but
  the service and every CAN node would still speak in colours, and the panel
  could not show the same fact in another way.
- **Controllers report over ZeroMQ instead of CAN.** The future REMS and other
  services could publish their state on IPC, and master-control-service
  subscribe to each. That ties services to each other's API libraries, and
  bypasses the simulated vehicle bus that EventHorizon exists to test; CAN
  heartbeats can also be simulated with `cansend` today, before any of those
  services exist.
- **Battery charge in the power controller's heartbeat.** One frame fewer,
  but heartbeats would no longer be the same for every node.
- **The generator or solar array as a node with its own heartbeat.** Simple
  to monitor, but real generators and arrays have no controller to send one;
  their status always comes from the power electronics.
- **A full CANopen NMT/heartbeat implementation.** The heartbeat ID scheme
  (`0x700 + node ID`) follows CANopen, but node state machines and SDO
  configuration are more than the simulation needs now.
