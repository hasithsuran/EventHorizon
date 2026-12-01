// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Android-style (Material 3) navigation bar along the bottom of the
// compositor window. The destinations sit centred in a fixed-width row;
// `currentIndex` is the selected one (Home at start-up).
//
// Selecting a destination only updates `currentIndex` for now; switching the
// compositor's view per destination comes later.
//
// Icons are placeholders from the Adwaita icon theme (symbolic, monochrome);
// replace `icon` in `destinations` with custom ones (e.g. "qrc:/icons/home.svg"
// as `source`) when available.

import QtQuick

Rectangle {
    id: bar

    property int currentIndex: 0

    readonly property var destinations: [
        { label: qsTr("Home"),            icon: "go-home-symbolic" },
        { label: qsTr("3D World"),        icon: "web-browser-symbolic" },
        { label: qsTr("Instrumentation"), icon: "power-profile-performance-symbolic" },
        { label: qsTr("Simulation"),      icon: "media-playback-start-symbolic" },
        { label: qsTr("Settings"),        icon: "emblem-system-symbolic" }
    ]

    // Material 3 baseline dark scheme. Named colorXxx rather than after the M3
    // roles: QML reads any property called on<Upper>... ("onSurface") as a
    // signal handler.
    readonly property color colorSurfaceContainer: "#211F26"
    readonly property color colorSecondaryContainer: "#4A4458"
    readonly property color colorOnSecondaryContainer: "#E8DEF8"
    readonly property color colorOnSurface: "#E6E0E9"
    readonly property color colorOnSurfaceVariant: "#CAC4D0"

    implicitHeight: 80
    color: colorSurfaceContainer

    Row {
        anchors.centerIn: parent
        spacing: 8

        Repeater {
            model: bar.destinations

            NavigationBarItem {
                required property var modelData
                required property int index

                // Wide enough for the longest label ("Instrumentation")
                width: 112
                text: modelData.label
                icon.name: modelData.icon
                checked: index === bar.currentIndex
                onClicked: bar.currentIndex = index

                indicatorColor: bar.colorSecondaryContainer
                activeIconColor: bar.colorOnSecondaryContainer
                activeLabelColor: bar.colorOnSurface
                inactiveColor: bar.colorOnSurfaceVariant
            }
        }
    }
}
