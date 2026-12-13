// SPDX-License-Identifier: GPL-3.0-or-later
// Launchpad / Spotlight.
//
// Replaces org.mangoos.spotlight (a Plasma plasmoid on MangoOS) and Tahoe's
// Launchpad: a full-screen blurred overlay with a search field and a grid of
// every installed application. Super+Space opens it, matching macOS's
// Spotlight shortcut.

import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Io
import Quickshell.Widgets

PanelWindow {
    id: pad

    visible: false
    WlrLayershell.namespace: "quickshell-launchpad"
    WlrLayershell.layer: WlrLayer.Overlay
    // Exclusive focus: typing goes to the search field, not the app below.
    WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive

    anchors { top: true; left: true; right: true; bottom: true }
    color: "transparent"
    exclusiveZone: 0

    onVisibleChanged: {
        if (visible) {
            search.text = "";
            search.forceActiveFocus();
        }
    }

    // A dim over the blur Hyprland applies to this namespace.
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.28)
        MouseArea { anchors.fill: parent; onClicked: pad.visible = false }
    }

    Keys.onEscapePressed: pad.visible = false

    Column {
        anchors.centerIn: parent
        width: Math.min(parent.width - 120, 980)
        spacing: 34

        // --- Search field ---------------------------------------------
        GlassSurface {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 420
            height: 42
            radius: Theme.capsuleRounding
            tintAlpha: 0.5

            Row {
                anchors { left: parent.left; leftMargin: 14
                          verticalCenter: parent.verticalCenter }
                spacing: 8

                Image {
                    source: "file:///usr/share/mangoos/symbols/control-search.svg"
                    width: Theme.panelIcon
                    height: Theme.panelIcon
                    sourceSize.width: Theme.panelIcon
                    sourceSize.height: Theme.panelIcon
                    anchors.verticalCenter: parent.verticalCenter
                }

                TextInput {
                    id: search
                    width: 360
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: 16
                    anchors.verticalCenter: parent.verticalCenter
                    onAccepted: {
                        if (grid.count > 0) pad.launch(pad.matches[0]);
                    }
                    Keys.onEscapePressed: pad.visible = false

                    Text {
                        visible: search.text === ""
                        text: "Search"
                        color: Theme.wash(0.45)
                        font: search.font
                    }
                }
            }
        }

        // --- App grid ----------------------------------------------------
        GridView {
            id: grid
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            height: Math.min(pad.height - 220, 560)
            cellWidth: 150
            cellHeight: 132
            clip: true
            model: pad.matches

            delegate: Item {
                width: grid.cellWidth
                height: grid.cellHeight

                Column {
                    anchors.centerIn: parent
                    spacing: 8

                    IconImage {
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: modelData.icon
                        implicitSize: 64
                        scale: hover.hovered ? 1.08 : 1.0
                        Behavior on scale {
                            NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
                        }
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: grid.cellWidth - 16
                        text: modelData.name
                        color: "white"
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        maximumLineCount: 2
                        wrapMode: Text.Wrap
                    }
                }

                HoverHandler { id: hover }
                TapHandler { onTapped: pad.launch(modelData) }
            }
        }
    }

    // --- Apps ------------------------------------------------------------
    // Quickshell reads the XDG desktop entries itself, so there is no need to
    // shell out or parse .desktop files here.
    readonly property var matches: {
        const q = search.text.trim().toLowerCase();
        const all = DesktopEntries.applications.values.filter(a => !a.noDisplay);
        const hits = q === ""
            ? all
            : all.filter(a => a.name.toLowerCase().includes(q)
                           || (a.genericName || "").toLowerCase().includes(q));
        return hits.sort((a, b) => a.name.localeCompare(b.name));
    }

    function launch(entry) {
        if (!entry) return;
        entry.execute();
        visible = false;
    }
}
