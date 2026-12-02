# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).
Design decisions behind these changes are recorded in [docs/adr](docs/adr/README.md).

## [Unreleased]

### Added

- Logging for all apps (spdlog, new `libs/logging`): each app logs to the
  terminal (colored) and to `~/.local/state/EventHorizon/logs/<app>.log`
  (rotated at 10 MiB, 5 files kept), every line tagged with the app name
  (`SimFy`, `master-control-module`, `compositor`), time and level. Set the
  level with `SPDLOG_LEVEL` (e.g. `debug`, or `SimFy=trace`) and the
  directory with `EVH_LOG_DIR`. Qt and QML messages go to the same log. See
  [ADR 0010](docs/adr/0010-logging-with-spdlog.md).
- compositor: home screen, the view the compositor now starts on. **New
  Simulation** asks for a project template (only "Mars Space Rover" for now)
  and a name, and creates `~/EventHorizon/Projects/<name>/<name>.ehproj`.
  Recently created or opened projects are listed on the right; click one to
  open it. Opening a project switches to the Simulation view, which now holds
  the master-control-module and SimFy windows. 3D World, Instrumentation and
  Settings show a placeholder.
- compositor: Android-style (Material 3) navigation bar along the bottom of the
  window with Home, 3D World, Instrumentation, Simulation and Settings. Icons
  are placeholders from the Adwaita icon theme.
- SimFy: directional sun with shadow-mapped shadows — the rover shades itself
  and the ground, hills shade everything, and the dust haze casts soft moving
  shade (and darkens in the rover's shadow). `SceneView.sunAzimuth` /
  `sunElevation` set the sun (right-drag in the window moves it);
  `SceneView.shadowsEnabled` turns shadows off. See
  [ADR 0008](docs/adr/0008-simfy-sun-shadow-mapping.md).
- SimFy: drifting Mars dust haze — 4000 soft particles animated on the GPU,
  following the terrain and the wind; `SceneView.dustEnabled` turns it off.
  SimFy renders continuously while it is on. See
  [ADR 0007](docs/adr/0007-simfy-dust-particles.md).
- SimFy: procedural Mars terrain under the rover — dunes, hills, pebbles and
  boulders displaced from a generated height map in the vertex shader, with
  sand/rock shading, grain, wind ripples and an edge fade. Generated in the
  background together with the model; the scene appears once both are ready.
  See [ADR 0006](docs/adr/0006-simfy-procedural-terrain.md).
- SimFy: `SceneView` exposes `status` (`Null`, `Loading`, `Ready`, `Error`) and
  `errorString`; the window shows "Loading model…" or the load error instead of
  an empty scene.
- master-control-module: QML module `EvH.MasterControl.UI` with the
  `FlipSwitch`, `ImageToggleSwitch` and `LedIndicator` controls.
- master-control-module: `--can-interface <name>` command-line option
  (default `vcan0`).
- Wayland compositor (`compositor`) that hosts master-control-module and SimFy
  side by side in one window, tiled by Wayland app_id.
- SimFy: 3D viewer for the rover model (`assets/space_rover.glb`, loaded with
  Assimp) with a drag-to-orbit camera.
- Per-component Doxygen documentation (`docs` target) and clang-format targets
  (`format`, `format-check`).
- master-control-module: virtual register map and SocketCAN message handling.

### Changed

- SimFy loads the model on a worker thread instead of inside the first rendered
  frame: the window appears immediately and the model is on screen after
  ~330 ms instead of ~450 ms (warm launch under the compositor, dev container).
  Textures are decoded in parallel and already converted for upload; identical
  embedded images are decoded and uploaded once (~11 MB less GPU memory for the
  rover). See [ADR 0004](docs/adr/0004-simfy-background-model-loading.md).
- SimFy is now a Qt Quick (QML) application (module `EvH.SimFy`). The OpenGL
  renderer is unchanged and hosted in a `QQuickFramebufferObject`; Qt Quick is
  forced onto the OpenGL graphics API. See
  [ADR 0002](docs/adr/0002-qml-for-compositor-hosted-apps.md) and
  [ADR 0003](docs/adr/0003-simfy-opengl-renderer-in-qt-quick.md).
- master-control-module is now a Qt Quick (QML) application (module
  `EvH.MasterControl`); the former `MainWindow` controller logic lives in the
  `ControlPanel` C++ backend exposed to QML.
- SimFy: camera pitch is limited to 5–85° (was ±85°) so the camera stays
  above the ground; `SceneView` gains `minCameraPitch`.
- Code moved to hierarchical namespaces (`EvH::MasterControl`, `EvH::SimFy`,
  `EvH::SimFy::Rendering`).
- Repository restructured into components under `apps/` and `services/`.
- Dev container: added `qml6-module-qtqml` so `qmllint` can resolve QtQml types,
  and Qt Quick runtime modules for the QML apps.

### Removed

- master-control-module: Qt Widgets UI (`MainWindow` and the widget-based
  `FlipSwitch`, `ImageToggleSwitch` and `LedIndicator`) and its Qt Widgets
  dependency.
- SimFy: Qt Widgets UI (the `QOpenGLWidget`-based `SceneView` and
  `QApplication`) and its Qt Widgets / Qt OpenGL Widgets dependencies.

### Fixed

- No information yet

[Unreleased]: https://github.com/hasithsuran/EventHorizon/commits/development
