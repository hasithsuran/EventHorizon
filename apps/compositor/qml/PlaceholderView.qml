// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Stand-in for navigation destinations that have no view yet.

import QtQuick
import QtQuick.Controls.impl

Rectangle {
    id: placeholder

    property string title
    property string iconName

    color: Theme.colorSurface

    Column {
        anchors.centerIn: parent
        spacing: 12

        IconImage {
            anchors.horizontalCenter: parent.horizontalCenter
            name: placeholder.iconName
            sourceSize.width: 48
            sourceSize.height: 48
            color: Theme.colorOutlineVariant
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: placeholder.title
            color: Theme.colorOnSurface
            font.family: Theme.fontFamily
            font.pixelSize: 22
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Coming soon")
            color: Theme.colorOnSurfaceVariant
            font.family: Theme.fontFamily
            font.pixelSize: 14
        }
    }
}
