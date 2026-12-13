// SPDX-License-Identifier: GPL-3.0-or-later
// The MangoOS menu bar.
//
// Replaces MangoOS's Plasma top panel and its plasmoids:
//   org.kde.mac.tahoe.liquid.globalmenu   â†’ the app name and menu titles
//   â€¦liquid-kde.controlcenter            â†’ the Control Center button
//   â€¦liquid-kde.wifi / .bluetooth / .battery â†’ the status items
//   org.mangoos.spotlight                â†’ the magnifier
// See Theme.qml for the provenance notice.

import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Hyprland
import Quickshell.Services.UPower
import Quickshell.Services.Pipewire

PanelWindow {
    id: bar

    // Set by shell.qml: the single Control Center and Launchpad instances.
    // Passed in rather than looked up, because a Variants delegate cannot see
    // ids declared outside it.
    required property var controlCenterPanel
    required property var launchpadPanel

    // hyprland.conf matches on this namespace to blur behind the bar:
    //   layerrule = blur, quickshell-bar
    WlrLayershell.namespace: "quickshell-bar"
    WlrLayershell.layer: WlrLayer.Top
    // The bar is always visible and windows tile below it, as on macOS.
    exclusiveZone: Theme.barHeight

    anchors { top: true; left: true; right: true }
    implicitHeight: Theme.barHeight
    color: "transparent"

    GlassSurface {
        anchors.fill: parent
        tintAlpha: Theme.barTintAlpha
        // The menu bar is flush with the screen edge: no rounding, and the
        // highlight belongs on the bottom edge instead of the top.
        radius: 0
        highlight: false
        border.width: 0

        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 1
            color: Theme.wash(0.10)
        }
    }

    // --- Left: the Mango menu, the active app, its menus ----------------

    Row {
        id: leftSide
        anchors {
            left: parent.left
            leftMargin: 8
            verticalCenter: parent.verticalCenter
        }
        spacing: 2

        PanelButton {
            iconSource: "file:///usr/share/mangoos/branding/mangoos-logo.svg"
            iconSize: 16
            onClicked: mangoMenu.visible = !mangoMenu.visible
        }

        PanelButton {
            // macOS shows the focused app's name in bold next to the logo.
            label: bar.activeAppName
            onClicked: {}
        }

        // The global menu (File, Edit, Viewâ€¦) is not solved yet: it needs a
        // D-Bus appmenu registrar, which Plasma provides and Hyprland does
        // not. Tracked in the README under "Does not port".
    }

    // Hyprland reports the focused window; fall back to the MangoOS name when
    // nothing is focused, as macOS falls back to Finder.
    readonly property string activeAppName: {
        const t = Hyprland.activeToplevel;
        if (!t || !t.lastIpcObject) return "Finder";
        const cls = t.lastIpcObject["initialClass"] || t.lastIpcObject["class"] || "";
        if (cls === "") return "Finder";
        // "org.mangoos.Finder" â†’ "Finder", "firefox" â†’ "Firefox".
        const leaf = cls.split(".").pop();
        return leaf.charAt(0).toUpperCase() + leaf.slice(1);
    }

    // --- Right: status items -------------------------------------------

    Row {
        id: rightSide
        anchors {
            right: parent.right
            rightMargin: 8
            verticalCenter: parent.verticalCenter
        }
        spacing: 0

        // Battery, coloured by ControlStyle.js's levelColor().
        PanelButton {
            visible: UPower.displayDevice && UPower.displayDevice.isLaptopBattery
            label: UPower.displayDevice
                   ? Math.round(UPower.displayDevice.percentage * 100) + "%"
                   : ""
            iconSource: "file:///usr/share/mangoos/symbols/control-battery-"
                        + bar.batteryState + ".svg"
            onClicked: controlCenterPanel.visible = true
        }

        PanelButton {
            iconSource: "file:///usr/share/mangoos/symbols/control-"
                        + (bar.sinkMuted ? "speaker-off" : "speaker") + ".svg"
            onClicked: controlCenterPanel.visible = true
        }

        PanelButton {
            iconSource: "file:///usr/share/mangoos/symbols/control-wifi.svg"
            onClicked: controlCenterPanel.visible = true
        }

        // Control Center.
        PanelButton {
            iconSource: "file:///usr/share/mangoos/symbols/control-settings.svg"
            active: controlCenterPanel.visible
            onClicked: controlCenterPanel.visible =
                       !controlCenterPanel.visible
        }

        // Spotlight, which on MangoOS is the org.mangoos.spotlight plasmoid.
        PanelButton {
            iconSource: "file:///usr/share/mangoos/symbols/control-search.svg"
            active: launchpadPanel.visible
            onClicked: launchpadPanel.visible =
                       !launchpadPanel.visible
        }

        // The clock. macOS: "Fri 5 Dec  14:47".
        PanelButton {
            label: bar.clockText
            onClicked: {}
        }
    }

    // --- Derived state ---------------------------------------------------

    readonly property string batteryState: {
        const d = UPower.displayDevice;
        if (!d) return "missing";
        if (d.state === UPowerDeviceState.Charging) return "charging";
        const pct = Math.round(d.percentage * 100);
        return String(Math.max(0, Math.min(100, Math.round(pct / 10) * 10)));
    }

    readonly property bool sinkMuted: {
        const sink = Pipewire.defaultAudioSink;
        return sink && sink.audio ? sink.audio.muted : false;
    }

    property string clockText: ""

    // One timer, not one per item. The menu bar clock shows minutes, so
    // ticking every second would be 59 wasted wakeups a minute on a laptop.
    Timer {
        interval: 1000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            const now = new Date();
            bar.clockText = Qt.formatDateTime(now, "ddd d MMM  H:mm");
            // Re-align to the top of the next minute after the first tick.
            interval = (60 - now.getSeconds()) * 1000;
        }
    }

    // Keep the Pipewire sink bound so `audio` is populated.
    PwObjectTracker { objects: [Pipewire.defaultAudioSink] }

    // The Mango menu (About This Mac, System Settings, Sleep, Log Outâ€¦).
    MangoMenu { id: mangoMenu }
}
