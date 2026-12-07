// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// One destination of the NavigationBar: a near-square ribbon button, laid out
// after the command ribbons of desktop CAD tools: the label on top, a 24 px
// icon underneath. The button is at least 64 x 64 and grows sideways to fit
// its label. `checked` marks the selected destination with a filled rounded
// background; hover and press show a translucent state layer.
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

    readonly property color contentColor: checked ? activeIconColor : inactiveColor

    implicitWidth: Math.max(64, Math.ceil(labelMetrics.advanceWidth) + 20)
    implicitHeight: 64
    padding: 0

    // Clicking must not take keyboard focus away from the client surfaces
    focusPolicy: Qt.NoFocus

    icon.width: 24
    icon.height: 24

    font.family: Theme.fontFamily
    font.pixelSize: 12
    font.weight: Font.Medium
    font.letterSpacing: 0.5

    TextMetrics {
        id: labelMetrics
        font: control.font
        text: control.text
    }

    // No ids inside background and contentItem: both are deferred properties,
    // and an id would force their creation to be immediate.
    background: Item {
        // Selected: filled with the indicator colour
        Rectangle {
            anchors.fill: parent
            radius: 8
            color: control.indicatorColor
            opacity: control.checked ? 1 : 0

            Behavior on opacity {
                NumberAnimation { duration: 150 }
            }
        }

        // State layer: hover 8 %, pressed 12 % of the content colour
        Rectangle {
            anchors.fill: parent
            radius: 8
            color: control.contentColor
            opacity: control.pressed ? 0.12 : control.hovered ? 0.08 : 0

            Behavior on opacity {
                NumberAnimation { duration: 100 }
            }
        }
    }

    contentItem: Item {
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 9
            text: control.text
            font: control.font
            color: control.checked ? control.activeLabelColor : control.inactiveColor
        }

        IconImage {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 9
            name: control.icon.name
            source: control.icon.source
            sourceSize.width: control.icon.width
            sourceSize.height: control.icon.height
            color: control.contentColor
        }
    }
}
