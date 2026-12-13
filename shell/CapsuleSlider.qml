// SPDX-License-Identifier: GPL-3.0-or-later
// A Control Center capsule slider: a tall rounded track with the glyph inside
// the filled part, as macOS draws brightness and volume.
//
// Ported from macOS Tahoe Liquid KDE's controlcenter plasmoid. See Theme.qml
// for the provenance notice.

import QtQuick

Column {
    id: slider

    property string title: ""
    property string symbol: ""
    property real value: 0      // 0..1

    signal moved(real value)

    spacing: 6

    Text {
        text: slider.title
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.tileTitleSize
        font.weight: Font.DemiBold
    }

    Item {
        width: parent.width
        height: 28

        // Track
        Rectangle {
            id: track
            anchors.fill: parent
            radius: height / 2
            color: Theme.wash(0.16)
            clip: true

            // Fill
            Rectangle {
                width: Math.max(track.height, track.width * slider.value)
                height: parent.height
                radius: parent.radius
                color: Theme.dark ? "#ffffff" : "#1d1d1f"
                opacity: 0.92
                Behavior on width {
                    enabled: !drag.active
                    NumberAnimation { duration: 120 }
                }
            }

            // The glyph sits at the left of the track, inverted over the fill.
            Image {
                anchors {
                    left: parent.left
                    leftMargin: 7
                    verticalCenter: parent.verticalCenter
                }
                width: Theme.panelIcon
                height: Theme.panelIcon
                source: "file:///usr/share/mangoos/symbols/control-"
                        + slider.symbol + ".svg"
                sourceSize.width: Theme.panelIcon
                sourceSize.height: Theme.panelIcon
            }
        }

        DragHandler {
            id: drag
            target: null
            xAxis.enabled: true
            yAxis.enabled: false
            onCentroidChanged: if (active) slider.commit(centroid.position.x)
        }

        TapHandler {
            onTapped: eventPoint => slider.commit(eventPoint.position.x)
        }
    }

    function commit(x) {
        const v = Math.max(0, Math.min(1, x / width));
        value = v;
        moved(v);
    }
}
