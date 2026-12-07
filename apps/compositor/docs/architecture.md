# Compositor

<a href="../../html/index.html">&larr; Back to EventHorizon overview</a>

## Overview

The compositor combines the EventHorizon Qt Quick apps (master-control-module and
SimFy) into one window. It is a
nested Wayland compositor built with Qt Wayland Compositor (QML scene, C++
host): it opens a normal window on the current desktop, creates its own
Wayland socket (`eventhorizon-wayland-0`) and launches each app as a Wayland client.

The apps themselves are unchanged; they are separate processes that render
through Wayland instead of X11.

## Layout

The window shows one view per navigation-bar destination: **Home** at
start-up (see [Home screen](#home-screen)), the tiled client windows under
**Simulation**, and a "coming soon" placeholder for the others. The
Simulation view:

```
┌──────────────────────── compositor window ─────────────────────────┐
│ ┌─────────────┐ ┌────────────────────────────────────────────────┐ │
│ │   master-   │ │                                                │ │
│ │   control-  │ │                    SimFy                       │ │
│ │   module    │ │       (configured to fill the remaining area)  │ │
│ │(full height)│ │ ┌──────────────────────────────────────────┐   │ │
│ │             │ │ │ Home 3D World Instrumentation Simulation │   │ │
│ │             │ │ │  (icon under each label)   ... Settings  │   │ │
│ └─────────────┘ └─┴── floating navigation bar (on top) ──────┴───┘ │
└────────────────────────────────────────────────────────────────────┘
```

Windows are tiled by their xdg `app_id`, which Qt sets to the executable name:

| app_id | Placement |
|--------|-----------|
| `master-control-module` | Left column, 280 px wide, full height |
| `SimFy` | Remaining area |
| anything else | Floats at the top-left corner |

Both tiles are re-sized whenever the compositor window is resized. Mouse and
keyboard input is forwarded to whichever client is under the pointer.

### Navigation bar

A floating navigation bar, styled after the command ribbons of desktop CAD
tools, sits centred 12 px above the bottom edge of the window, on top of the
current view: a rounded panel (Material 3 baseline dark colours, 1 px outline,
soft drop shadow) with five near-square buttons: Home, 3D World,
Instrumentation, Simulation and Settings. Each button shows its label on top
and its icon underneath; it is at least 64 × 64 px and grows sideways to fit
its label. The selected destination is filled with the secondary container
colour; hover and press show a translucent state layer.

The views fill the whole window under the bar. In the Simulation view the bar
covers the bottom centre of the clients (SimFy keeps rendering underneath);
the compositor's own views (Home, placeholders) stop above it. The bar is
drawn by the compositor itself, not by a client: clicks, hovers and wheel
events anywhere on the panel are handled by the bar and never reach the
client underneath, and its buttons never take keyboard focus, so typing still
goes to the client under the pointer.

Each destination has an `id` (`home`, `world`, `instrumentation`,
`simulation`, `settings`); `main.qml` shows the view matching
`NavigationBar.currentId`, and `NavigationBar.select(id)` switches from code.
Clients in the hidden Simulation view receive no frame callbacks, so they stop
rendering until it is shown again.

The icons are placeholders from the Adwaita icon theme (monochrome "symbolic"
SVGs, tinted with the scheme's icon colours). Without a desktop environment
(dev container, offscreen) Qt has no icon theme and only searches `:/icons`, so
`setupIconTheme()` in `src/main.cpp` adds the XDG icon directories
(`/usr/share/icons`) to the search path and selects Adwaita. To use custom icons, change the `destinations` list in
`qml/NavigationBar.qml` (and set `icon.source` instead of `icon.name`).

### Home screen

`qml/HomeView.qml` is the default view: a welcome pane with a **New
Simulation** button on the left, and the recent projects on the right (name,
project file path, last opened), most recent first. Clicking a recent project
opens it.

New Simulation opens `qml/NewProjectDialog.qml`: pick a template from the
dropdown (only "Mars Space Rover" for now) and enter a name. The name is
validated as you type; Create is enabled once it is valid. Creating or opening
a project makes it the current one (shown in the window title) and switches to
the Simulation view. Errors (e.g. a recent project that was deleted) appear
under the button.

`ProjectManager` (C++, the `projectManager` context property) does the work:

- **Project layout:** `~/EventHorizon/Projects/<name>/<name>.ehproj`, a JSON
  file with `format: "eventhorizon-project"`, `version: 1`, `name`,
  `template` (e.g. `mars-rover`) and `created`. Templates add no project
  content yet.
- **Names:** 1–64 letters, digits, spaces, `-`, `_` and `.`; no leading dot
  or space; no existing folder of that name.
- **Recent projects:** at most 10, stored with QSettings
  (`~/.config/EventHorizon/compositor.conf` on Linux). Missing projects are
  dropped on start-up, or when opening them fails.

The compositor's own UI shares the Material 3 dark colours in the
`qml/Theme.qml` singleton (declared in `qml/qmldir`, which lists every QML
type in the folder). Qt Quick Controls (dialog, text field, dropdown) use the
Material style, set in `src/main.cpp`; buttons are the M3 `qml/M3Button.qml`.

### Display scaling

The Wayland output always reports scale 1, but the compositor window itself
may be scaled by the desktop (HiDPI, `Xft.dpi`, `QT_SCALE_FACTOR`). To keep
clients the same size as their tiles, the compositor:

1. launches clients with `QT_SCALE_FACTOR` set to its own device pixel ratio, and
2. sends configure sizes in device pixels (tile size × scale factor).

## Components

| Part | Role |
|------|------|
| ClientLauncher | Starts each app with `WAYLAND_DISPLAY`, `QT_QPA_PLATFORM=wayland`, the compositor's scale factor and client decorations disabled; kills them on exit |
| ProjectManager | Creates and opens projects (`.ehproj`), lists templates, keeps the recent-projects list |
| `qml/main.qml` | `WaylandCompositor` scene: output window, xdg-shell, server-side decoration hint, per-destination views and the tiling logic |
| `qml/Theme.qml` | Material 3 dark colour scheme shared by the compositor's own UI (singleton) |
| `qml/NavigationBar.qml` | Bottom navigation bar: destination list and selected destination |
| `qml/NavigationBarItem.qml` | One destination: icon, active indicator, state layer and label |
| `qml/HomeView.qml` | Home screen: New Simulation button and recent projects |
| `qml/NewProjectDialog.qml` | Template + name dialog for a new project |
| `qml/RecentProjectItem.qml` | One row of the recent-projects list |
| `qml/M3Button.qml` | Material 3 filled / text button |
| `qml/PlaceholderView.qml` | Stand-in for destinations without a view |
| `src/main.cpp` | Ensures `XDG_RUNTIME_DIR` exists, sets the icon theme and controls style, creates the ProjectManager, loads the QML scene, launches the clients |

## Notes

- Client executables are taken from their CMake build locations, so build the
  whole project (building `compositor` also builds both apps).
- Without GPU/EGL support the compositor logs
  `Failed to initialize EGL display` and clients use shared-memory buffers.
  This is expected in the dev container and does not affect output.
- Any other Wayland client can be started manually against the socket:
  `WAYLAND_DISPLAY=eventhorizon-wayland-0 QT_QPA_PLATFORM=wayland <app>`

## Known Limitations

- **TODO: move `qml/Theme.qml` into a shared QML module.** The Material 3
  colour scheme is only available to the compositor's own UI; master-control-module
  and SimFy hard-code their own colours, so the apps don't look consistent.
  Move `Theme.qml` (and reusable controls such as `M3Button.qml`) into a
  project-wide QML module (e.g. `libs/ui-theme`, built with
  `qt_add_qml_module` like `master-control-module/ui`) that every app links
  and imports. That also removes the need for the compositor's hand-written
  `qml/qmldir`, which exists only to declare the singleton.

## See Also

- <a href="../../html/index.html">EventHorizon system architecture</a>
