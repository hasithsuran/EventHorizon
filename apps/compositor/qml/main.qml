// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// EventHorizon compositor scene.
//
// The view for the selected destination fills the window, and the
// navigation bar (NavigationBar.qml) floats on top of it, centred near the
// bottom edge. Views:
//   Home       -> HomeView (new project / recent projects); shown at start-up
//   Simulation -> the tiled client windows (below)
//   others     -> PlaceholderView until they get real views
//
// In the Simulation view, client windows are tiled by their xdg app_id (Qt
// uses the executable name):
//   master-control-module -> left column, full height
//   SimFy                 -> fills the remaining space (the bar covers its
//                            bottom centre)
//   anything else         -> floats at the top-left corner
// Tiled clients are re-configured whenever the compositor window is resized.
//
// Sizes: QML items are in logical pixels, but clients interpret configure
// sizes in surface pixels (the output reports scale 1 and clients run with
// QT_SCALE_FACTOR = clientScaleFactor). Configure sizes are therefore
// logical size * clientScaleFactor, which maps 1:1 onto the window's pixels.

import QtQuick
import QtQuick.Window
import QtQuick.Controls.Material
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell

WaylandCompositor {
    id: compositor

    socketName: compositorSocket

    readonly property string mcmAppId: "master-control-module"
    readonly property string simAppId: "SimFy"
    readonly property int mcmWidth: 280 // logical; matches the app's fixed width

    property var mcmToplevel: null
    property var simToplevel: null

    WaylandOutput {
        id: output
        sizeFollowsWindow: true

        window: Window {
            id: window
            width: 1600
            height: 720
            visible: true
            title: projectManager.currentProjectName === ""
                   ? "EventHorizon"
                   : projectManager.currentProjectName + " — EventHorizon"
            color: "#0d0f12"

            // Style for the Qt Quick Controls used by the compositor's own UI
            Material.theme: Material.Dark
            Material.accent: Theme.colorPrimary

            // Gap between the floating navigation bar and the window's bottom edge
            readonly property int navigationBarMargin: 12
            // Bottom strip the bar covers; the compositor's own views keep clear of it
            readonly property real navigationBarClearance: navigationBar.height
                                                           + 2 * navigationBarMargin

            Item {
                id: contentArea
                anchors.fill: parent

                // Behind the compositor's own views, which stop above the bar:
                // the strip under them gets the same surface colour
                Rectangle {
                    anchors.fill: parent
                    color: Theme.colorSurface
                    visible: navigationBar.currentId !== "simulation"
                }

                HomeView {
                    anchors.fill: parent
                    anchors.bottomMargin: window.navigationBarClearance
                    visible: navigationBar.currentId === "home"
                    onProjectOpened: navigationBar.select("simulation")
                }

                // Hidden clients get no frame callbacks, so they stop rendering
                // while another view is shown.
                Item {
                    id: simulationView
                    anchors.fill: parent
                    visible: navigationBar.currentId === "simulation"

                    Item {
                        id: mcmSlot
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: compositor.mcmWidth
                        clip: true

                        onHeightChanged: compositor.configureTiles()
                    }

                    Item {
                        id: simSlot
                        anchors.left: mcmSlot.right
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        clip: true

                        onWidthChanged: compositor.configureTiles()
                        onHeightChanged: compositor.configureTiles()
                    }
                }

                PlaceholderView {
                    anchors.fill: parent
                    anchors.bottomMargin: window.navigationBarClearance
                    visible: navigationBar.currentId !== "home"
                             && navigationBar.currentId !== "simulation"
                    title: navigationBar.currentDestination.label
                    iconName: navigationBar.currentDestination.icon
                }
            }

            // Above the views (declared after them); clicks on it never reach a client
            NavigationBar {
                id: navigationBar
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: window.navigationBarMargin
            }

            Item {
                id: floatingLayer
                anchors.fill: parent
            }
        }
    }

    XdgShell {
        onToplevelCreated: (toplevel, xdgSurface) => compositor.handleToplevel(toplevel, xdgSurface)
    }

    // Tell clients the compositor owns decorations, so they draw none
    XdgDecorationManagerV1 {
        preferredMode: XdgToplevel.ServerSideDecoration
    }

    Component {
        id: surfaceItemComponent

        ShellSurfaceItem {
            onSurfaceDestroyed: destroy()
        }
    }

    // Qt clients send app_id right after creating the toplevel, so it may not
    // be known yet when toplevelCreated fires.
    function handleToplevel(toplevel, xdgSurface) {
        if (toplevel.appId !== "") {
            place(toplevel, xdgSurface)
            return
        }
        const onAppId = function () {
            toplevel.appIdChanged.disconnect(onAppId)
            place(toplevel, xdgSurface)
        }
        toplevel.appIdChanged.connect(onAppId)
    }

    function place(toplevel, xdgSurface) {
        if (toplevel.appId === mcmAppId) {
            surfaceItemComponent.createObject(mcmSlot, { shellSurface: xdgSurface })
            mcmToplevel = toplevel
            xdgSurface.surface.surfaceDestroyed.connect(() => mcmToplevel = null)
        } else if (toplevel.appId === simAppId) {
            surfaceItemComponent.createObject(simSlot, { shellSurface: xdgSurface })
            simToplevel = toplevel
            xdgSurface.surface.surfaceDestroyed.connect(() => simToplevel = null)
        } else {
            surfaceItemComponent.createObject(floatingLayer, { shellSurface: xdgSurface })
            return
        }
        configureTiles()
    }

    function configureTile(toplevel, slot) {
        if (!toplevel || slot.width <= 0 || slot.height <= 0)
            return
        const size = Qt.size(Math.round(slot.width * clientScaleFactor),
                             Math.round(slot.height * clientScaleFactor))
        // Plain configure (no maximized state), so ShellSurfaceItem keeps it in its slot
        toplevel.sendConfigure(size, [])
    }

    function configureTiles() {
        configureTile(mcmToplevel, mcmSlot)
        configureTile(simToplevel, simSlot)
    }
}
