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

```
┌──────────────────────── compositor window ─────────────────────────┐
│ ┌─────────────┐ ┌────────────────────────────────────────────────┐ │
│ │   master-   │ │                                                │ │
│ │   control-  │ │                    SimFy                       │ │
│ │   module    │ │       (configured to fill the remaining area)  │ │
│ │(full height)│ │                                                │ │
│ └─────────────┘ └────────────────────────────────────────────────┘ │
│        Home   3D World   Instrumentation   Simulation   Settings   │
└────────────────────────────────────────────────────────────────────┘
```

Windows are tiled by their xdg `app_id`, which Qt sets to the executable name:

| app_id | Placement |
|--------|-----------|
| `master-control-module` | Left column, 280 px wide, full height above the navigation bar |
| `SimFy` | Remaining area |
| anything else | Floats at the top-left corner |

Both tiles are re-sized whenever the compositor window is resized. Mouse and
keyboard input is forwarded to whichever client is under the pointer.

### Navigation bar

An Android-style navigation bar (Material 3 spec, baseline dark colour scheme)
runs along the bottom of the window, 80 px high, with five destinations centred:
Home, 3D World, Instrumentation, Simulation and Settings. The selected
destination is shown with a pill-shaped indicator behind its icon; hover and
press show a translucent state layer. The bar is drawn by the compositor
itself, not by a client, and its buttons never take keyboard focus, so typing
still goes to the client under the pointer.

Selecting a destination only updates `NavigationBar.currentIndex` (Home at
start-up); switching views per destination is not implemented yet.

The icons are placeholders from the Adwaita icon theme (monochrome "symbolic"
SVGs, tinted with the scheme's icon colours). Without a desktop environment
(dev container, offscreen) Qt has no icon theme and only searches `:/icons`, so
`setupIconTheme()` in `src/main.cpp` adds the XDG icon directories
(`/usr/share/icons`) to the search path and selects Adwaita. To use custom icons, change the `destinations` list in
`qml/NavigationBar.qml` (and set `icon.source` instead of `icon.name`).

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
| `qml/main.qml` | `WaylandCompositor` scene: output window, xdg-shell, server-side decoration hint and the tiling logic |
| `qml/NavigationBar.qml` | Bottom navigation bar: destination list, selected index and Material 3 colours |
| `qml/NavigationBarItem.qml` | One destination: icon, active indicator, state layer and label |
| `src/main.cpp` | Ensures `XDG_RUNTIME_DIR` exists, sets the icon theme, loads the QML scene, launches the clients |

## Notes

- Client executables are taken from their CMake build locations, so build the
  whole project (building `compositor` also builds both apps).
- Without GPU/EGL support the compositor logs
  `Failed to initialize EGL display` and clients use shared-memory buffers.
  This is expected in the dev container and does not affect output.
- Any other Wayland client can be started manually against the socket:
  `WAYLAND_DISPLAY=eventhorizon-wayland-0 QT_QPA_PLATFORM=wayland <app>`

## See Also

- <a href="../../html/index.html">EventHorizon system architecture</a>
