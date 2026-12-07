// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Floating navigation bar: a rounded panel of ribbon-style buttons
// (NavigationBarItem: label on top, icon underneath) that main.qml places
// centred near the bottom of the compositor window, on top of the current
// view. It sizes itself to its buttons. `currentIndex` is the selected
// destination (Home at start-up).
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

    readonly property int padding: 6

    implicitWidth: buttons.implicitWidth + 2 * padding
    implicitHeight: buttons.implicitHeight + 2 * padding
    radius: 12
    color: Theme.colorSurfaceContainer
    border.width: 1
    border.color: Theme.colorOutlineVariant

    // Soft drop shadow: two translucent layers drawn under the panel (z < 0),
    // so the bar reads as floating above the client underneath. Plain
    // rectangles, no shader effect.
    Rectangle {
        z: -1
        anchors.fill: parent
        anchors.margins: -2
        anchors.topMargin: 0
        anchors.bottomMargin: -5
        radius: bar.radius + 2
        color: "black"
        opacity: 0.18
    }
    Rectangle {
        z: -1
        anchors.fill: parent
        anchors.bottomMargin: -2
        radius: bar.radius
        color: "black"
        opacity: 0.3
    }

    // Swallow presses, hovers and wheel events on the panel itself (padding and
    // gaps between buttons), so they never reach the client underneath
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: wheel => wheel.accepted = true
    }

    Row {
        id: buttons
        anchors.centerIn: parent
        spacing: 4

        Repeater {
            model: bar.destinations

            NavigationBarItem {
                required property var modelData
                required property int index

                text: modelData.label
                icon.name: modelData.icon
                checked: index === bar.currentIndex
                onClicked: bar.currentIndex = index

                indicatorColor: Theme.colorSecondaryContainer
                activeIconColor: Theme.colorOnSecondaryContainer
                activeLabelColor: Theme.colorOnSecondaryContainer
                inactiveColor: Theme.colorOnSurfaceVariant
            }
        }
    }
}
