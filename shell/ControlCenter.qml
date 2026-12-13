// SPDX-License-Identifier: GPL-3.0-or-later
// Control Center.
//
// Ported from macOS Tahoe Liquid KDE's controlcenter plasmoid
// (org.kde.mac-tahoe-liquid-kde.controlcenter): the tile grid, the capsule
// sliders and the 12 px semibold tile titles all come from its QML and
// ControlStyle.js. See Theme.qml for the provenance notice.

import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Io
import Quickshell.Services.UPower
import Quickshell.Services.Pipewire

PanelWindow {
    id: cc

    visible: false
    WlrLayershell.namespace: "quickshell-controlcenter"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: WlrKeyboardFocus.OnDemand

    anchors { top: true; left: true; right: true; bottom: true }
    color: "transparent"
    exclusiveZone: 0

    MouseArea {
        anchors.fill: parent
        onClicked: cc.visible = false
    }

    Keys.onEscapePressed: cc.visible = false

    GlassSurface {
        id: panel
        anchors { right: parent.right; rightMargin: 8; top: parent.top }
        anchors.topMargin: Theme.barHeight + 4
        width: 320
        height: content.implicitHeight + 24
        tintAlpha: 0.82
        radius: 18

        Column {
            id: content
            anchors { left: parent.left; right: parent.right; top: parent.top }
            anchors.margins: 12
            spacing: 10

            // --- Connectivity: a 2x2 of round toggles in one tile ---------
            GlassSurface {
                width: parent.width
                height: 104
                tintAlpha: 0.10
                radius: 14

                Grid {
                    anchors.centerIn: parent
                    columns: 2
                    rowSpacing: 6
                    columnSpacing: 18

                    Repeater {
                        model: [
                            { title: "Wi-Fi",     sym: "wifi",      on: true  },
                            { title: "Bluetooth", sym: "bluetooth", on: true  },
                            { title: "AirDrop",   sym: "airdrop-off", on: false },
                            { title: "Focus",     sym: "moon",      on: false }
                        ]

                        delegate: Row {
                            spacing: 8

                            Rectangle {
                                width: Theme.circleIcon + 8
                                height: width
                                radius: width / 2
                                color: modelData.on ? "#0a84ff" : Theme.wash(0.16)
                                anchors.verticalCenter: parent.verticalCenter

                                Image {
                                    anchors.centerIn: parent
                                    width: Theme.panelIcon
                                    height: Theme.panelIcon
                                    source: "file:///usr/share/mangoos/symbols/control-"
                                            + modelData.sym + ".svg"
                                    sourceSize.width: Theme.panelIcon
                                    sourceSize.height: Theme.panelIcon
                                }

                                TapHandler { onTapped: cc.toggle(modelData.title) }
                            }

                            Text {
                                text: modelData.title
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.tileTitleSize
                                font.weight: Font.DemiBold
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }
            }

            // --- Display brightness ---------------------------------------
            CapsuleSlider {
                width: parent.width
                title: "Display"
                symbol: "sun"
                value: cc.brightness
                onMoved: v => cc.setBrightness(v)
            }

            // --- Sound ------------------------------------------------------
            CapsuleSlider {
                width: parent.width
                title: "Sound"
                symbol: cc.sinkMuted ? "speaker-off" : "speaker"
                value: cc.volume
                onMoved: v => cc.setVolume(v)
            }

            // --- Battery and Energy Mode ------------------------------------
            GlassSurface {
                width: parent.width
                height: 52
                tintAlpha: 0.10
                radius: 14
                visible: UPower.displayDevice
                         && UPower.displayDevice.isLaptopBattery

                Row {
                    anchors { left: parent.left; leftMargin: 12
                              verticalCenter: parent.verticalCenter }
                    spacing: 10

                    Text {
                        text: "Battery"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.tileTitleSize
                        font.weight: Font.DemiBold
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    // The charge bar, coloured by ControlStyle.js's levelColor.
                    Rectangle {
                        width: 120
                        height: 8
                        radius: 4
                        color: Theme.wash(0.16)
                        anchors.verticalCenter: parent.verticalCenter

                        Rectangle {
                            width: parent.width * cc.batteryLevel / 100
                            height: parent.height
                            radius: parent.radius
                            color: Theme.levelColor(cc.batteryLevel,
                                                    cc.batteryCharging, false)
                            Behavior on width { NumberAnimation { duration: 240 } }
                        }
                    }

                    Text {
                        text: Math.round(cc.batteryLevel) + "%"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.captionSize
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
        }
    }

    // --- State ------------------------------------------------------------

    readonly property real batteryLevel:
        UPower.displayDevice ? UPower.displayDevice.percentage * 100 : 0
    readonly property bool batteryCharging:
        UPower.displayDevice
        && UPower.displayDevice.state === UPowerDeviceState.Charging

    readonly property bool sinkMuted: {
        const s = Pipewire.defaultAudioSink;
        return s && s.audio ? s.audio.muted : false;
    }
    readonly property real volume: {
        const s = Pipewire.defaultAudioSink;
        return s && s.audio ? s.audio.volume : 0;
    }
    PwObjectTracker { objects: [Pipewire.defaultAudioSink] }

    property real brightness: 1.0

    // brightnessctl reports absolute values; normalise to 0..1.
    Process {
        id: readBrightness
        command: ["sh", "-c", "echo $(brightnessctl g) $(brightnessctl m)"]
        running: cc.visible
        stdout: StdioCollector {
            onStreamFinished: {
                const parts = text.trim().split(/\s+/).map(Number);
                if (parts.length === 2 && parts[1] > 0)
                    cc.brightness = parts[0] / parts[1];
            }
        }
    }

    Process { id: proc }

    function setBrightness(v) {
        brightness = v;
        proc.command = ["brightnessctl", "set", Math.round(v * 100) + "%"];
        proc.running = true;
    }

    function setVolume(v) {
        const s = Pipewire.defaultAudioSink;
        if (s && s.audio) s.audio.volume = v;
    }

    function toggle(which) {
        const cmds = {
            "Wi-Fi":     ["sh", "-c", "nmcli radio wifi | grep -q enabled && nmcli radio wifi off || nmcli radio wifi on"],
            "Bluetooth": ["sh", "-c", "bluetoothctl show | grep -q 'Powered: yes' && bluetoothctl power off || bluetoothctl power on"],
            "Focus":     ["sh", "-c", "makoctl mode -t do-not-disturb 2>/dev/null || true"]
        };
        if (!cmds[which]) return;
        proc.command = cmds[which];
        proc.running = true;
    }
}
