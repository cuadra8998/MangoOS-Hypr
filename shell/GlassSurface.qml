// SPDX-License-Identifier: GPL-3.0-or-later
// A Liquid Glass surface: translucent tint, hairline edge, soft inner
// highlight along the top.
//
// The actual blur is Hyprland's, applied per layer-shell namespace by the
// `layerrule = blur, …` lines in hyprland.conf. Doing it here instead (with a
// MultiEffect / ShaderEffect) would blur a snapshot rather than what is really
// behind the surface, and would cost a full offscreen pass per frame — the
// exact expense this port exists to avoid.

import QtQuick

Rectangle {
    id: glass

    // How opaque the tint over the blur is. Panels sit higher than the bar.
    property real tintAlpha: 0.55
    // Draw the top highlight that gives the glass its lit edge.
    property bool highlight: true

    color: Theme.tint(tintAlpha)
    radius: Theme.panelRounding
    border.width: 1
    border.color: Theme.wash(0.12)
    antialiasing: true

    // macOS catches light on the upper edge of a glass surface.
    Rectangle {
        visible: glass.highlight
        anchors { left: parent.left; right: parent.right; top: parent.top }
        anchors.margins: parent.radius > 0 ? 1 : 0
        height: 1
        radius: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.5; color: Theme.wash(0.18) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }
}
