// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Android-style (Material 3) navigation bar along the bottom of the
// compositor window. The destinations sit centred in a fixed-width row;
// `currentIndex` is the selected one (Home at start-up).
//
// `currentId` is the selected destination's id; main.qml shows the matching
// view. Use `select(id)` to switch destinations from code.
//
// Icons are placeholders from the Adwaita icon theme (symbolic, monochrome);
// replace `icon` in `destinations` with custom ones (e.g. "qrc:/icons/home.svg"
// as `source`) when available.

import QtQuick

Rectangle {
    id: bar

    property int currentIndex: 0

    readonly property var destinations: [
        { id: "home",            label: qsTr("Home"),            icon: "go-home-symbolic" },
        { id: "world",           label: qsTr("3D World"),        icon: "web-browser-symbolic" },
        { id: "instrumentation", label: qsTr("Instrumentation"), icon: "power-profile-performance-symbolic" },
        { id: "simulation",      label: qsTr("Simulation"),      icon: "media-playback-start-symbolic" },
        { id: "settings",        label: qsTr("Settings"),        icon: "emblem-system-symbolic" }
    ]

    readonly property var currentDestination: destinations[currentIndex]
    readonly property string currentId: currentDestination.id

    function select(id) {
        const index = destinations.findIndex(d => d.id === id)
        if (index >= 0)
            currentIndex = index
    }

    implicitHeight: 80
    color: Theme.colorSurfaceContainer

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

                indicatorColor: Theme.colorSecondaryContainer
                activeIconColor: Theme.colorOnSecondaryContainer
                activeLabelColor: Theme.colorOnSurface
                inactiveColor: Theme.colorOnSurfaceVariant
            }
        }
    }
}
