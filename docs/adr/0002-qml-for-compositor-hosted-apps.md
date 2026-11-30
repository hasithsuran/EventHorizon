# ADR 0002: Qt Quick (QML) for the apps hosted by the compositor

- **Status:** Accepted
- **Date:** 2026-11-30

## Context

The compositor is a nested Wayland compositor built with Qt Wayland Compositor
and a QML scene. It launches master-control-module and SimFy as Wayland
clients and tiles their windows by app_id. Both apps were Qt Widgets
applications: master-control-module drew custom widgets with the CPU, and SimFy
rendered through a `QOpenGLWidget`.

The goal is to make the apps easier to integrate with the compositor and to
build their UIs in the same declarative toolkit as the compositor itself.

## Decision

Port both apps to Qt Quick:

- Each app is a `qt_add_qml_module` (`EvH.MasterControl`, `EvH.SimFy`) whose
  `Main.qml` window is loaded by `QQmlApplicationEngine`.
- C++ holds logic and state and exposes it to QML through registered types
  (`ControlPanel`, `SceneView`); QML holds layout and input handling.
- Reusable controls live in their own QML module (`EvH.MasterControl.UI`).
- Qt 6.4 (the Debian 12 dev container) is the minimum version; workarounds for
  it (explicit `qrc:/qt/qml` import path, explicit `RESOURCE_PREFIX`, explicit
  module imports) are kept until the minimum is raised.
- The executable names are unchanged, so the Wayland app_ids the compositor
  tiles by stay the same.

## Consequences

- One UI toolkit across compositor and apps; UI changes no longer need C++
  widget code, and `qmllint` checks the QML at build time (`*_qmllint` targets).
- Launch time is essentially unchanged. Measured in the dev container under the
  compositor (warm launch): master-control-module's first frame moved from
  ~170–210 ms to ~250 ms, because Qt Quick initializes OpenGL and its scene graph
  where the widgets drew with the CPU; SimFy was unchanged at ~400–470 ms until
  the model is on screen (dominated by model loading, see [ADR 0004](0004-simfy-background-model-loading.md)).
- master-control-module now needs working OpenGL. On software rendering or a
  remote/forwarded X display it costs more to start than the CPU-drawn widgets
  did.
- The dev container needs the Qt Quick runtime modules and, for `qmllint`,
  `qml6-module-qtqml`.

## Alternatives considered

- **Keep Qt Widgets.** The compositor already hosts widget apps as Wayland
  clients, but UI work would stay split between C++ widgets (apps) and QML
  (compositor).
