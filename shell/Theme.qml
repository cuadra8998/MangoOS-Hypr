// SPDX-License-Identifier: GPL-3.0-or-later
//
// COPYRIGHT AND PROVENANCE NOTICE
// The style tokens below are ported from macOS Tahoe Liquid KDE
//   https://github.com/lestercorderomurillo/macos-tahoe-liquid-kde
// specifically ControlStyle.js (type scale, control metrics, battery colours)
// and from MangoOS's Finder Ink.qml (the light/dark palette and the wash/tint
// helpers):
//   https://github.com/cuadra8998/MangoOS  — apps/finder/qml/Ink.qml
// Porting this to Quickshell does not make it new work. Both are GPL-3.0 and
// both are credited here and in the README. Do not strip this notice.
pragma Singleton

import QtQuick
import Quickshell

Singleton {
    id: theme

    // --- Appearance ---------------------------------------------------
    // Follows the same switch MangoOS's apps read; defaults to dark, which is
    // what the MangoOS screenshots ship with.
    property bool dark: true

    // --- Palette (Ink.qml) ---------------------------------------------
    readonly property color text: dark ? "white" : "#1d1d1f"
    readonly property color window: dark ? "#1e1e1f" : "#f6f6f6"
    readonly property color raised: dark ? "#2a2a2c" : "#ffffff"

    // A see-through overlay for hovers, borders and fills: white over dark,
    // black over light.
    function wash(alpha) {
        return dark ? Qt.rgba(1, 1, 1, alpha) : Qt.rgba(0, 0, 0, alpha * 0.85);
    }

    // The translucent glass tint of panels and sidebars. Hyprland's layerrule
    // supplies the actual blur behind it; this is only the tint on top.
    function tint(alpha) {
        return dark ? Qt.rgba(0.17, 0.17, 0.18, alpha)
                    : Qt.rgba(0.97, 0.97, 0.98, alpha);
    }

    // --- Type scale (ControlStyle.js) -----------------------------------
    // Logical pixels, deliberately independent of any icon-size preference.
    readonly property string fontFamily: "SF Pro Text"
    readonly property int bodySize: 13
    readonly property int captionSize: 11
    readonly property int tileTitleSize: 12      // Control Center tile titles

    // --- Control metrics (ControlStyle.js) ------------------------------
    readonly property int panelIcon: 18
    readonly property int panelButtonWidth: 30
    readonly property int actionIcon: 22
    readonly property int circleIcon: 26

    // --- Menu bar -------------------------------------------------------
    readonly property int barHeight: 26
    readonly property real barTintAlpha: 0.55

    // --- Glass surfaces --------------------------------------------------
    readonly property int panelRounding: 12
    readonly property int capsuleRounding: 21

    // --- Battery (ControlStyle.js levelColor / lowPowerYellow) ------------
    readonly property color lowPowerYellow: "#ffcc00"

    function levelColor(level, charging, lowPower) {
        if (!charging && level <= 10) return "#ff3b30";
        if (lowPower) return lowPowerYellow;
        if (!charging && level <= 20) return "#ff9500";
        return "#34c759";
    }

    function energySymbol(profile) {
        return profile === "power-saver" ? "battery-20"
             : profile === "performance" ? "speedometer"
             : "battery";
    }
}
