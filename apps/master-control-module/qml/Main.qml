// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Master control panel window.
//
//   left column : POWER flip switch, CH 1..CH 4 bat switches, build/bus info
//   right column: status LEDs in three groups
//     CONTROL    SYS (service reachable), CAN (bus online), PWR (power switch)
//     SUBSYSTEMS REMS, RAD, THRM, ARM, MOB: link state of each controller
//     POWER      BATT (charge level), GEN (primary power source: RTG or solar
//                array, as reported by the power controller)
//
// All state comes from `panel` (ControlPanel), which mirrors the state of
// master-control-service. The service reports states (online, fault, low,
// ...); which colour an LED shows for a state is decided here, in the
// *Color() functions below. Controls only request changes; the service
// updates its register map and the bindings below reflect it, whether the
// change came from the UI or over CAN.
//
// The window is 280 px wide (the compositor tiles it in a 280 px column) and
// may be given any height.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
// Explicit: Qt 6.4's implicit directory import does not expose the module's C++ types
import EvH.MasterControl
import EvH.MasterControl.UI as UI

Window {
    id: root

    required property ControlPanel panel
    required property string buildDate

    // --- State -> LED colour -------------------------------------------------

    // Offline: off; online: green; warning: amber; fault: red
    function linkColor(state: int): int {
        switch (state) {
        case ControlPanel.Online:
            return UI.LedIndicator.Green
        case ControlPanel.Warning:
            return UI.LedIndicator.Amber
        case ControlPanel.Fault:
            return UI.LedIndicator.Red
        default:
            return UI.LedIndicator.Off
        }
    }

    function subsystemColor(subsystem: int): int {
        return linkColor(panel.subsystemStates[subsystem] ?? ControlPanel.Offline)
    }

    // Charge level, made worse by a warning or fault of the power controller:
    // unknown: off; normal: green; low: amber; critical: red
    function batteryColor(): int {
        const powerLink = panel.subsystemStates[ControlPanel.Power] ?? ControlPanel.Offline
        if (panel.batteryLevel === ControlPanel.Critical || powerLink === ControlPanel.Fault)
            return UI.LedIndicator.Red
        if (panel.batteryLevel === ControlPanel.Low || powerLink === ControlPanel.Warning)
            return UI.LedIndicator.Amber
        if (panel.batteryLevel === ControlPanel.Normal)
            return UI.LedIndicator.Green
        return UI.LedIndicator.Off
    }

    width: 280
    minimumWidth: 280
    maximumWidth: 280
    height: 680
    visible: true
    title: "Master Control Module"
    color: "#232323"

    component PanelLabel: Text {
        horizontalAlignment: Text.AlignHCenter
        color: "#999999"
        font.pointSize: 8
        font.letterSpacing: 2
    }

    component FooterText: Text {
        horizontalAlignment: Text.AlignHCenter
        color: "#555555"
        font.pointSize: 7
        font.letterSpacing: 1
    }

    // Heading above a group of LEDs
    component GroupLabel: Text {
        topPadding: 10
        bottomPadding: 0
        color: "#6f6f6f"
        font.pointSize: 6
        font.letterSpacing: 2
    }

    // One LED with its label on the right and an optional detail line below the label
    component StatusLed: Row {
        id: statusLed

        required property string label
        property int ledColor: UI.LedIndicator.Off
        property string detail: ""

        spacing: 4

        UI.LedIndicator {
            color: statusLed.ledColor
            Accessible.name: statusLed.label
        }

        Column {
            anchors.verticalCenter: parent.verticalCenter

            PanelLabel {
                text: statusLed.label
            }

            FooterText {
                visible: statusLed.detail !== ""
                text: statusLed.detail
                color: "#808080"
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "#232323" }
            GradientStop { position: 1.0; color: "#3d3d3d" }
        }
    }

    // --- Left panel: switches ------------------------------------------------
    Item {
        id: leftPanel

        // Content is centred between 16 px (left) and 8 px (right) margins
        readonly property real centerOffset: (16 - 8) / 2

        anchors.left: parent.left
        anchors.right: rightPanel.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        Column {
            anchors.top: parent.top
            anchors.topMargin: 24
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.horizontalCenterOffset: leftPanel.centerOffset
            spacing: 4

            UI.FlipSwitch {
                anchors.horizontalCenter: parent.horizontalCenter
                checked: root.panel.powerOn
                Accessible.name: qsTr("Power")
                onToggleRequested: on => root.panel.setPower(on)
            }

            PanelLabel {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("POWER")
            }

            Item { width: 1; height: 8 }

            Repeater {
                model: root.panel.channelCount

                Column {
                    id: channel

                    required property int index
                    readonly property string name: qsTr("CH %1").arg(index + 1)

                    spacing: 4
                    bottomPadding: 6

                    UI.ImageToggleSwitch {
                        anchors.horizontalCenter: parent.horizontalCenter
                        offSource: Qt.resolvedUrl("assets/switch_off.png")
                        onSource: Qt.resolvedUrl("assets/switch_on.png")
                        checked: root.panel.channelStates[channel.index] ?? false
                        Accessible.name: channel.name
                        onToggleRequested: on => root.panel.setChannel(channel.index, on)
                    }

                    PanelLabel {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: channel.name
                    }
                }
            }
        }

        Column {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.horizontalCenterOffset: leftPanel.centerOffset
            spacing: 6

            FooterText {
                anchors.horizontalCenter: parent.horizontalCenter
                text: !root.panel.serviceOnline ? qsTr("Service offline")
                      : root.panel.busOnline ? qsTr("CAN %1 online").arg(root.panel.canInterface)
                                             : qsTr("CAN %1 offline").arg(root.panel.canInterface)
                color: root.panel.busOnline ? "#555555" : "#c8821e"
            }

            FooterText {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Master Control Module  v%1\nBuild %2").arg(Qt.application.version).arg(root.buildDate)
            }
        }
    }

    // --- Right panel: status LEDs --------------------------------------------
    Item {
        id: rightPanel

        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: ledColumn.width + 8 + 16

        Column {
            id: ledColumn

            x: 8
            y: 24 - 10 // the first GroupLabel's topPadding
            spacing: 6 // keeps the glow of neighbouring LEDs apart

            GroupLabel { text: qsTr("CONTROL") }

            StatusLed {
                label: qsTr("SYS")
                ledColor: root.panel.serviceOnline ? UI.LedIndicator.Green : UI.LedIndicator.Red
            }
            StatusLed {
                label: qsTr("CAN")
                ledColor: !root.panel.serviceOnline ? UI.LedIndicator.Off
                          : root.panel.busOnline ? UI.LedIndicator.Green : UI.LedIndicator.Red
            }
            StatusLed {
                label: qsTr("PWR")
                ledColor: root.panel.serviceOnline && root.panel.powerOn ? UI.LedIndicator.Green
                                                                         : UI.LedIndicator.Off
            }

            GroupLabel { text: qsTr("SUBSYSTEMS") }

            StatusLed {
                label: qsTr("REMS")
                ledColor: root.subsystemColor(ControlPanel.Rems)
            }
            StatusLed {
                label: qsTr("RAD")
                ledColor: root.subsystemColor(ControlPanel.Rad)
            }
            StatusLed {
                label: qsTr("THRM")
                ledColor: root.subsystemColor(ControlPanel.Thermal)
            }
            StatusLed {
                label: qsTr("ARM")
                ledColor: root.subsystemColor(ControlPanel.Arm)
            }
            StatusLed {
                label: qsTr("MOB")
                ledColor: root.subsystemColor(ControlPanel.Mobility)
            }

            GroupLabel { text: qsTr("POWER") }

            StatusLed {
                label: qsTr("BATT")
                ledColor: root.batteryColor()
                detail: root.panel.batteryCharge >= 0 ? qsTr("%1 %").arg(root.panel.batteryCharge)
                                                      : ""
            }
            StatusLed {
                // Named after the reported source type
                label: root.panel.powerSourceType === ControlPanel.Rtg ? qsTr("RTG")
                       : root.panel.powerSourceType === ControlPanel.Solar ? qsTr("SOLAR")
                                                                           : qsTr("GEN")
                ledColor: root.linkColor(root.panel.powerSourceState)
                detail: root.panel.powerSourceOutput >= 0 ? qsTr("%1 W").arg(root.panel.powerSourceOutput)
                                                          : ""
            }
        }
    }
}
