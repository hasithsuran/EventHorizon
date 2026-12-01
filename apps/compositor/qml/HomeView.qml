// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Home screen: the starting point of the UI workflow and the view the
// compositor launches into.
//
//   left:  welcome text and the "New Simulation" button (template + name dialog)
//   right: recently created/opened projects, most recent first; click to open
//
// Emits `projectOpened` after a project has been created or opened, so the
// compositor can switch to the Simulation view. Errors reported by
// projectManager are shown in a banner under the button.

import QtQuick
import QtQuick.Controls.impl

Rectangle {
    id: home

    signal projectOpened()

    color: Theme.colorSurface

    // Runs in HomeView's scope, not the delegate's: opening a project reorders
    // recentProjects, which destroys the clicked delegate mid-handler.
    function openRecent(path) {
        errorBanner.text = ""
        if (projectManager.openProject(path))
            projectOpened()
    }

    Connections {
        target: projectManager
        function onErrorOccurred(message) { errorBanner.text = message }
    }

    // Left: welcome + primary action
    Item {
        id: startPane
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: recentPane.left

        Column {
            anchors.left: parent.left
            anchors.leftMargin: 48
            anchors.right: parent.right
            anchors.rightMargin: 48
            anchors.verticalCenter: parent.verticalCenter
            spacing: 16

            Text {
                text: qsTr("EventHorizon")
                color: Theme.colorOnSurface
                font.family: Theme.fontFamily
                font.pixelSize: 45
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("Start a new simulation, or pick up a recent project.")
                color: Theme.colorOnSurfaceVariant
                font.family: Theme.fontFamily
                font.pixelSize: 16
                font.letterSpacing: 0.5
            }

            Item { width: 1; height: 8 }

            M3Button {
                text: qsTr("New Simulation")
                icon.name: "list-add-symbolic"
                focusPolicy: Qt.TabFocus
                onClicked: {
                    errorBanner.text = ""
                    newProjectDialog.open()
                }
            }

            Text {
                id: errorBanner
                width: parent.width
                visible: text !== ""
                wrapMode: Text.Wrap
                color: Theme.colorError
                font.family: Theme.fontFamily
                font.pixelSize: 14
            }
        }
    }

    // Right: recent projects
    Rectangle {
        id: recentPane
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 16
        width: Math.max(360, parent.width * 0.42)
        radius: 16
        color: Theme.colorSurfaceContainerLow

        Text {
            id: recentTitle
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 24
            text: qsTr("Recent projects")
            color: Theme.colorOnSurface
            font.family: Theme.fontFamily
            font.pixelSize: 22
        }

        ListView {
            id: recentList
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: recentTitle.bottom
            anchors.bottom: parent.bottom
            anchors.margins: 8
            anchors.topMargin: 16
            clip: true
            spacing: 4
            model: projectManager.recentProjects

            delegate: RecentProjectItem {
                required property var modelData

                width: ListView.view.width
                name: modelData.name
                path: modelData.path
                lastOpened: modelData.lastOpened
                onClicked: home.openRecent(path)
            }
        }

        // Empty state
        Column {
            anchors.centerIn: parent
            visible: recentList.count === 0
            spacing: 12

            IconImage {
                anchors.horizontalCenter: parent.horizontalCenter
                name: "folder-symbolic"
                sourceSize.width: 48
                sourceSize.height: 48
                color: Theme.colorOutlineVariant
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("No recent projects yet")
                color: Theme.colorOnSurfaceVariant
                font.family: Theme.fontFamily
                font.pixelSize: 14
            }
        }
    }

    NewProjectDialog {
        id: newProjectDialog
        anchors.centerIn: parent
        onCreated: home.projectOpened()
    }
}
