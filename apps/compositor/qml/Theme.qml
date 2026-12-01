// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Material 3 baseline dark colour scheme shared by the compositor's own UI
// (navigation bar, home screen, ...).
//
// Roles are named colorXxx rather than after the M3 role names: QML reads any
// property called on<Upper>... ("onSurface") as a signal handler.

pragma Singleton

import QtQuick

QtObject {
    readonly property color colorPrimary: "#D0BCFF"
    readonly property color colorOnPrimary: "#381E72"
    readonly property color colorSecondaryContainer: "#4A4458"
    readonly property color colorOnSecondaryContainer: "#E8DEF8"
    readonly property color colorError: "#F2B8B5"

    readonly property color colorSurface: "#141218"
    readonly property color colorSurfaceContainerLow: "#1D1B20"
    readonly property color colorSurfaceContainer: "#211F26"
    readonly property color colorSurfaceContainerHigh: "#2B2930"
    readonly property color colorOnSurface: "#E6E0E9"
    readonly property color colorOnSurfaceVariant: "#CAC4D0"
    readonly property color colorOutlineVariant: "#49454F"

    readonly property string fontFamily: "Roboto"
}
