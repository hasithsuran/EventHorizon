# ADR 0012: master-control-service, ZeroMQ between processes, launch control script

- **Status:** Accepted
- **Date:** 2026-12-03

## Context

master-control-module was one process doing two jobs: the ECU (register map,
CAN register protocol on `vcan0`) and the control panel UI (QML). With CAN
moving entirely inside the container (ADR 0011), the CAN side becomes one of
several cooperating processes there, and more background services are planned
(watchdog, storage, logger; see the architecture overview). The ECU should run
without a window, start before the UI, and keep running while the UI restarts.

That needs:

- a headless service under `services/` that owns the CAN bus;
- a way for the panel, and later other modules, to talk to services in the
  same container, without touching the host;
- a way to start and stop background services.

## Decision

- **master-control-service** (`services/master-control-service`) runs the
  ECU headless: RegisterMap, CanBus and the CAN register protocol move there
  from master-control-module, unchanged on the wire. master-control-module
  becomes only the panel UI, a client of the service. It loses its
  `--can-interface` option, which the service now has.
- **ZeroMQ for messaging between processes** (`libs/ipc`, EvH::Ipc), driven
  by the Qt event loop (`QSocketNotifier` on `ZMQ_FD`):
  - endpoints are abstract Unix sockets, `ipc://@eventhorizon/<service>/<channel>`,
    which exist only in the container's network namespace and leave no files;
  - every message is two frames, a topic (the message type) and a JSON payload;
  - each service publishes its API in a small library shared with its clients
    (`master-control-api`, `MasterControl/Api.h`).
- **Service pattern:** state is broadcast on PUB/SUB, on every change and
  periodically (every 1 s); commands arrive on PUSH/PULL. The periodic state
  doubles as a heartbeat: a client that hears nothing for 3 s shows the
  service offline. Commands are fire-and-forget; their effect comes back in
  the state.
- **CAN stays the vehicle bus**, between ECUs and simulated vehicle nodes.
  ZeroMQ connects UIs and tools to services. The panel is not a CAN node.
- **`scripts/services.sh {start|stop|restart|status}`** launches every
  background service listed in it: in the background, with PID files and
  terminal output in `/tmp/eventhorizon-<uid>`, stopped with SIGTERM (the
  services quit cleanly and flush their logs). `start` also ensures `vcan0`.
  New services are added to its `SERVICES` list.

## Consequences

- The ECU runs and answers on CAN without any UI; the panel can be closed and
  reopened, and shows "Service offline" when the service is not running.
- One messaging library for every future service. ZeroMQ is already in the
  dev container (libzmq 4.3, cppzmq 4.9), and Python (the planned rover API)
  can use the same endpoints with pyzmq.
- Running EventHorizon is now two steps: `scripts/services.sh start`, then the
  compositor or an app.
- The panel no longer changes state locally: a switch moves only after the
  service confirms it, so with the service down the panel is read-only.
- JSON is easy to read and debug, but not compact; acceptable for UI rates,
  not for high-rate sensor data (which would get a binary payload or stay on
  CAN).

## Alternatives considered

- **Unix socket + JSON lines (QLocalSocket).** No new dependency and simple,
  but publish/subscribe, reconnection and many-to-one would have to be built
  by hand for every service.
- **D-Bus.** Standard on Linux desktops, but needs a bus daemon running in the
  container, and its object model is heavier than the few messages needed.
- **The compositor starts the services.** Already launches the apps, but
  services should not depend on a UI process, and must run when apps are
  started on their own.
- **Start the services on container start.** They are often not built yet at
  that point, and would have to be restarted by hand after every rebuild
  anyway.
