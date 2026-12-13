// SPDX-License-Identifier: GPL-3.0-or-later
// The Mango menu — macOS's Apple menu. On MangoOS this is Tahoe's launcher
// plasmoid; here it is a layer-shell popover.

import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Io

PanelWindow {
    id: menu

    visible: false
    WlrLayershell.namespace: "quickshell-mangomenu"
    WlrLayershell.layer: WlrLayer.Overlay
    // Takes the keyboard so Escape closes it, as a macOS menu does.
    WlrLayershell.keyboardFocus: WlrKeyboardFocus.OnDemand

    anchors { top: true; left: true; bottom: true; right: true }
    color: "transparent"
    exclusiveZone: 0

    // Click anywhere outside to dismiss.
    MouseArea {
        anchors.fill: parent
        onClicked: menu.visible = false
    }

    Keys.onEscapePressed: menu.visible = false

    GlassSurface {
        x: 6
        y: Theme.barHeight + 4
        width: 230
        implicitHeight: items.implicitHeight + 12
        height: implicitHeight
        tintAlpha: 0.82

        Column {
            id: items
            anchors { left: parent.left; right: parent.right; top: parent.top }
            anchors.margins: 6
            spacing: 1

            Repeater {
                model: [
                    { label: "About This Mac",      action: "about" },
                    { label: "",                    action: "" },
                    { label: "System Settings…",    action: "settings" },
                    { label: "Force Quit…",         action: "forcequit" },
                    { label: "",                    action: "" },
                    { label: "Sleep",               action: "sleep" },
                    { label: "Restart…",            action: "restart" },
                    { label: "Shut Down…",          action: "shutdown" },
                    { label: "",                    action: "" },
                    { label: "Lock Screen",         action: "lock" },
                    { label: "Log Out…",            action: "logout" }
                ]

                delegate: Item {
                    width: items.width
                    height: modelData.label === "" ? 9 : 26

                    // Separator
                    Rectangle {
                        visible: modelData.label === ""
                        anchors.centerIn: parent
                        width: parent.width - 10
                        height: 1
                        color: Theme.wash(0.12)
                    }

                    Rectangle {
                        visible: modelData.label !== ""
                        anchors.fill: parent
                        radius: 5
                        color: hover.hovered ? Theme.wash(0.14) : "transparent"

                        Text {
                            anchors {
                                left: parent.left; leftMargin: 10
                                verticalCenter: parent.verticalCenter
                            }
                            text: modelData.label
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                        }
                    }

                    HoverHandler { id: hover; enabled: modelData.label !== "" }
                    TapHandler {
                        enabled: modelData.label !== ""
                        onTapped: { menu.run(modelData.action); menu.visible = false; }
                    }
                }
            }
        }
    }

    Process { id: proc }

    function run(action) {
        const cmds = {
            "about":     ["mangoos-system-settings", "--page", "about"],
            "settings":  ["mangoos-system-settings"],
            "forcequit": ["mangoos-system-settings", "--page", "forcequit"],
            "sleep":     ["systemctl", "suspend"],
            "restart":   ["systemctl", "reboot"],
            "shutdown":  ["systemctl", "poweroff"],
            "lock":      ["loginctl", "lock-session"],
            "logout":    ["hyprctl", "dispatch", "exit"]
        };
        if (!cmds[action]) return;
        proc.command = cmds[action];
        proc.running = true;
    }
}
