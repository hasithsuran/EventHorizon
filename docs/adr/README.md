# Architecture Decision Records

Significant design decisions for EventHorizon, one file per decision, in the
format described in [ADR 0001](0001-record-architecture-decisions.md).
Records are not rewritten once accepted: a changed decision gets a new record
that supersedes the old one.

| ADR | Title | Status |
|-----|-------|--------|
| [0001](0001-record-architecture-decisions.md) | Record architecture decisions | Accepted |
| [0002](0002-qml-for-compositor-hosted-apps.md) | Qt Quick (QML) for the apps hosted by the compositor | Accepted |
| [0003](0003-simfy-opengl-renderer-in-qt-quick.md) | Keep SimFy's OpenGL renderer inside Qt Quick | Accepted |
| [0004](0004-simfy-background-model-loading.md) | Load SimFy models in the background | Accepted |
| [0005](0005-simfy-gpu-compressed-textures.md) | GPU-compressed (BC7) textures for SimFy | Proposed, deferred |
| [0006](0006-simfy-procedural-terrain.md) | Procedural Mars terrain by vertex-shader displacement | Accepted |
| [0007](0007-simfy-dust-particles.md) | Mars dust haze as stateless GPU particles | Accepted |
| [0008](0008-simfy-sun-shadow-mapping.md) | Directional sun with shadow-mapped rover and dust shadows | Accepted |
| [0009](0009-semantic-versioning.md) | Semantic versioning with one project-wide version | Accepted |
| [0010](0010-logging-with-spdlog.md) | Logging with spdlog, one tagged logger per module | Accepted |
| [0011](0011-can-inside-the-dev-container.md) | Keep the CAN bus inside the dev container | Accepted |
| [0012](0012-master-control-service-and-zeromq-ipc.md) | master-control-service, ZeroMQ between processes, launch control script | Accepted |
| [0013](0013-subsystem-states-not-led-colours.md) | master-control-service reports subsystem states, the panel responsible for various visualizations | Accepted |
| [0014](0014-virtual-ecu-firmware-and-rv32-emulator.md) | Virtual ECU firmware on a custom RV32 emulator written in C | Proposed, deferred |
| [0015](0015-simfy-dust-shadow-resolution-and-gpu-timing.md) | Lower-resolution dust shadow layer and per-pass GPU timing in SimFy | Accepted (amends 0008) |

To add a record, copy the newest one, take the next number, add a row
here, and add a `\subpage` line to [nav.dox](nav.dox) so the record is
nested under this page in the generated Doxygen docs. User-visible effects also go into [CHANGELOG.md](../../CHANGELOG.md).
