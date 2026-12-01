// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// One destination of the NavigationBar, laid out per the Material 3 navigation
// bar spec: a 24 px icon inside a 64 x 32 pill-shaped active indicator, with a
// 12 px label underneath. `checked` marks the selected destination; the
// indicator grows out from the icon when it becomes selected.
//
// Set `icon.name` to a freedesktop theme icon or `icon.source` to an image
// (prefer monochrome icons: they are tinted with the M3 icon colours).

import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

T.AbstractButton {
    id: control

    // Material 3 colour roles, assigned by NavigationBar
    property color indicatorColor
    property color activeIconColor
    property color activeLabelColor
    property color inactiveColor

    implicitWidth: 80
    implicitHeight: 80
    padding: 0

    // Clicking must not take keyboard focus away from the client surfaces
    focusPolicy: Qt.NoFocus

    icon.width: 24
    icon.height: 24

    // No ids inside: contentItem is a deferred property, and an id would force
    // its creation to be immediate.
    contentItem: Item {
        Item {
            width: 64
            height: 32
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 12

            // Active indicator: expands from the icon's width to the full pill
            Rectangle {
                anchors.centerIn: parent
                height: parent.height
                width: control.checked ? parent.width : control.icon.width
                radius: height / 2
                color: control.indicatorColor
                opacity: control.checked ? 1 : 0

                Behavior on width {
                    NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                }
                Behavior on opacity {
                    NumberAnimation { duration: 100 }
                }
            }

            // State layer: hover 8 %, pressed 12 % of the icon colour
            Rectangle {
                anchors.fill: parent
                radius: height / 2
                color: control.checked ? control.activeIconColor : control.inactiveColor
                opacity: control.pressed ? 0.12 : control.hovered ? 0.08 : 0

                Behavior on opacity {
                    NumberAnimation { duration: 100 }
                }
            }

            IconImage {
                anchors.centerIn: parent
                name: control.icon.name
                source: control.icon.source
                sourceSize.width: control.icon.width
                sourceSize.height: control.icon.height
                color: control.checked ? control.activeIconColor : control.inactiveColor
            }
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 48 // 12 top padding + 32 indicator + 4 gap
            text: control.text
            font.family: "Roboto"
            font.pixelSize: 12
            font.weight: control.checked ? Font.Bold : Font.Medium
            font.letterSpacing: 0.5
            color: control.checked ? control.activeLabelColor : control.inactiveColor
        }
    }
}
