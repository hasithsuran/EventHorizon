// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// SimFy window: the 3D scene fills the window.
//
// Drag with the left mouse button (or one finger) to orbit the camera around
// the model: horizontal drag changes yaw, vertical drag changes pitch
// (SceneView clamps it). There is no panning or zoom.
//
// Drag with the right mouse button to move the sun: horizontal drag turns it
// around the scene, vertical drag raises or lowers it (and with it the length
// of the shadows).
//
// The model loads in the background: the window appears at once and a status
// line is shown until the model is ready (or if it fails to load).

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
// Explicit: Qt 6.4's implicit directory import does not expose the module's C++ types
import EvH.SimFy

Window {
    id: root

    required property url modelSource

    width: 1280
    height: 720
    visible: true
    title: "SimFy"
    color: "#0d0f14" // matches the scene's clear color

    SceneView {
        id: scene

        anchors.fill: parent
        source: root.modelSource

        DragHandler {
            readonly property real degreesPerPixel: 0.4
            property point lastPos

            target: null // drives the camera, not the item's position
            cursorShape: Qt.ClosedHandCursor

            // Start from the press point so the drag threshold isn't lost
            onActiveChanged: if (active) lastPos = centroid.pressPosition
            onCentroidChanged: {
                if (!active)
                    return
                const pos = centroid.position
                // Drag right -> model turns right; drag down -> view from higher up
                scene.cameraYaw -= (pos.x - lastPos.x) * degreesPerPixel
                scene.cameraPitch += (pos.y - lastPos.y) * degreesPerPixel
                lastPos = pos
            }
        }

        DragHandler {
            readonly property real degreesPerPixel: 0.3
            property point lastPos

            target: null // drives the sun
            acceptedButtons: Qt.RightButton
            cursorShape: Qt.SizeAllCursor

            onActiveChanged: if (active) lastPos = centroid.pressPosition
            onCentroidChanged: {
                if (!active)
                    return
                const pos = centroid.position
                // Drag right -> sun moves right around the scene; drag up -> sun rises
                scene.sunAzimuth -= (pos.x - lastPos.x) * degreesPerPixel
                scene.sunElevation -= (pos.y - lastPos.y) * degreesPerPixel
                lastPos = pos
            }
        }
    }

    Text {
        anchors.centerIn: parent
        visible: scene.status === SceneView.Loading || scene.status === SceneView.Error
        text: scene.status === SceneView.Error ? "Failed to load model: " + scene.errorString
                                               : "Loading model…"
        color: scene.status === SceneView.Error ? "#d9534f" : "#8a93a6"
        font.pointSize: 10
        font.letterSpacing: 1
    }
}
