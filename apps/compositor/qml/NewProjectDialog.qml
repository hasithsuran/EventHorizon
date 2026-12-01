// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// "New Simulation" dialog: pick a project template and a name, then create the
// project under projectManager.projectsRoot. Emits `created` once the project
// exists and is the current one.
//
// Uses the Material controls style (set in main.cpp) for the dropdown and
// text field, with the compositor's M3 colours.

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Dialog {
    id: dialog

    signal created()

    readonly property string trimmedName: nameField.text.trim()
    // Validation runs on every edit; the message is shown once the user has typed something
    readonly property string nameProblem: projectManager.validateName(nameField.text)
    readonly property bool canCreate: nameProblem === "" && templateBox.currentIndex >= 0

    title: qsTr("New Simulation")
    modal: true
    focus: true
    width: 440
    padding: 24
    topPadding: 16

    Material.theme: Material.Dark
    Material.accent: Theme.colorPrimary
    Material.foreground: Theme.colorOnSurface

    // M3 dialog container, headline and scrim. Material's own background
    // relies on a shader drop-shadow effect that does not render everywhere
    // (e.g. software renderer), leaving the dialog body transparent.
    background: Rectangle {
        radius: 28
        color: Theme.colorSurfaceContainerHigh
    }

    header: Text {
        leftPadding: 24
        rightPadding: 24
        topPadding: 24
        text: dialog.title
        color: Theme.colorOnSurface
        font.family: Theme.fontFamily
        font.pixelSize: 24
    }

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.5)
    }

    onAboutToShow: {
        nameField.text = ""
        templateBox.currentIndex = 0
        nameField.forceActiveFocus()
    }

    function tryCreate() {
        if (!canCreate)
            return
        if (projectManager.createProject(trimmedName, templateBox.currentValue)) {
            close()
            created()
        }
    }

    Column {
        width: parent.width
        spacing: 8

        Label {
            text: qsTr("Template")
            color: Theme.colorOnSurfaceVariant
            font.pixelSize: 12
        }
        ComboBox {
            id: templateBox
            width: parent.width
            model: projectManager.templates
            textRole: "name"
            valueRole: "id"
        }

        Item { width: 1; height: 8 }

        Label {
            text: qsTr("Name")
            color: Theme.colorOnSurfaceVariant
            font.pixelSize: 12
        }
        TextField {
            id: nameField
            width: parent.width
            placeholderText: qsTr("e.g. Rover Traverse 1")
            maximumLength: 64
            selectByMouse: true
            onAccepted: dialog.tryCreate()
        }
        Label {
            width: parent.width
            wrapMode: Text.Wrap
            font.pixelSize: 12
            color: nameField.text !== "" && dialog.nameProblem !== "" ? Theme.colorError
                                                                     : Theme.colorOnSurfaceVariant
            text: nameField.text !== "" && dialog.nameProblem !== ""
                  ? dialog.nameProblem
                  : qsTr("Created in %1").arg(projectManager.projectsRoot + "/"
                                              + (dialog.trimmedName || "…"))
        }
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + 24

        Row {
            id: buttons
            anchors.right: parent.right
            anchors.rightMargin: 24
            anchors.top: parent.top
            spacing: 8

            M3Button {
                filled: false
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }
            M3Button {
                text: qsTr("Create")
                enabled: dialog.canCreate
                onClicked: dialog.tryCreate()
            }
        }
    }
}
