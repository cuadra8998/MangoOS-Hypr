// SPDX-License-Identifier: GPL-3.0-or-later
// A menu bar item: an icon and/or a label in a hover capsule.
//
// Ported from macOS Tahoe Liquid KDE's PanelButton.qml / PanelCapsule.qml
// (org.kde.mac-tahoe-liquid-kde.controlcenter/contents/ui). See Theme.qml for
// the provenance notice.

import QtQuick
import QtQuick.Effects

Item {
    id: button

    property string label: ""
    property string iconSource: ""
    property bool active: false
    property int iconSize: Theme.panelIcon

    signal clicked()

    implicitWidth: Math.max(Theme.panelButtonWidth, row.implicitWidth + 14)
    implicitHeight: Theme.barHeight - 4

    // The hover capsule. macOS shows it only on hover or while the item's
    // menu is open.
    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: button.active ? Theme.wash(0.18)
             : hover.hovered ? Theme.wash(0.10)
             : "transparent"
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 4

        Item {
            visible: button.iconSource !== ""
            width: button.iconSize
            height: button.iconSize
            anchors.verticalCenter: parent.verticalCenter

            Image {
                id: glyph
                anchors.fill: parent
                source: button.iconSource
                sourceSize.width: button.iconSize
                sourceSize.height: button.iconSize
                smooth: true
                visible: false      // drawn by the effect below
            }

            // Menu bar glyphs are monochrome masks tinted to the text colour.
            MultiEffect {
                anchors.fill: parent
                source: glyph
                colorization: 1.0
                colorizationColor: Theme.text
            }
        }

        Text {
            visible: button.label !== ""
            text: button.label
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    HoverHandler { id: hover }

    TapHandler {
        onTapped: button.clicked()
    }
}
