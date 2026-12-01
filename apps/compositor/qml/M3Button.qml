// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Material 3 common button: "filled" (primary action) or "text" (low emphasis,
// e.g. Cancel in a dialog). 40 px high, fully rounded, optional leading icon.

import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

T.Button {
    id: control

    /// true: filled button; false: text button
    property bool filled: true

    readonly property color contentColor: !enabled ? Qt.rgba(Theme.colorOnSurface.r, Theme.colorOnSurface.g, Theme.colorOnSurface.b, 0.38)
                                        : filled ? Theme.colorOnPrimary : Theme.colorPrimary

    implicitWidth: Math.max(64, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: 40
    leftPadding: filled ? (icon.name !== "" || icon.source.toString() !== "" ? 16 : 24) : 12
    rightPadding: filled ? 24 : 12

    icon.width: 18
    icon.height: 18

    background: Rectangle {
        radius: height / 2
        color: !control.filled ? "transparent"
             : control.enabled ? Theme.colorPrimary
             : Qt.rgba(Theme.colorOnSurface.r, Theme.colorOnSurface.g, Theme.colorOnSurface.b, 0.12)

        // State layer: hover 8 %, pressed 12 % (keyboard focus 12 %)
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: control.contentColor
            opacity: !control.enabled ? 0
                   : control.pressed || control.visualFocus ? 0.12
                   : control.hovered ? 0.08 : 0
        }
    }

    contentItem: IconLabel {
        spacing: 8
        icon: control.icon
        text: control.text
        color: control.contentColor
        font.family: Theme.fontFamily
        font.pixelSize: 14
        font.weight: Font.Medium
        font.letterSpacing: 0.1
    }
}
