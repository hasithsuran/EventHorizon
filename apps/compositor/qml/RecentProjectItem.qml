// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// One row of the home screen's recent-projects list (Material 3 two-line list
// item): folder icon, project name, project file path and when it was last
// opened. Clicking emits `clicked`.

import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

T.AbstractButton {
    id: control

    property string name
    property string path
    property date lastOpened

    implicitHeight: 72
    leftPadding: 16
    rightPadding: 24

    background: Rectangle {
        radius: 12
        color: Theme.colorOnSurface
        opacity: control.pressed ? 0.12 : control.hovered || control.visualFocus ? 0.08 : 0
    }

    contentItem: Item {
        IconImage {
            id: folderIcon
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            name: "folder-symbolic"
            sourceSize.width: 24
            sourceSize.height: 24
            color: Theme.colorOnSurfaceVariant
        }

        Column {
            anchors.left: folderIcon.right
            anchors.leftMargin: 16
            anchors.right: openedLabel.left
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            Text {
                width: parent.width
                text: control.name
                elide: Text.ElideRight
                color: Theme.colorOnSurface
                font.family: Theme.fontFamily
                font.pixelSize: 16
                font.letterSpacing: 0.5
            }
            Text {
                width: parent.width
                text: control.path
                elide: Text.ElideMiddle
                color: Theme.colorOnSurfaceVariant
                font.family: Theme.fontFamily
                font.pixelSize: 14
                font.letterSpacing: 0.25
            }
        }

        Text {
            id: openedLabel
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: isNaN(control.lastOpened.getTime()) ? ""
                : Qt.formatDateTime(control.lastOpened, "d MMM yyyy, hh:mm")
            color: Theme.colorOnSurfaceVariant
            font.family: Theme.fontFamily
            font.pixelSize: 11
            font.weight: Font.Medium
            font.letterSpacing: 0.5
        }
    }
}
