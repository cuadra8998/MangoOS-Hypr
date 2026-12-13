// SPDX-License-Identifier: GPL-3.0-or-later
// A stand-in for kpipewire's PipeWireSourceItem.
//
// The MangoOS dock draws live window previews by pairing a
// TaskManager.ScreencastingRequest with this item. On Plasma, KWin answers the
// request with a PipeWire node id and this item renders that stream.
//
// Hyprland exposes window capture through hyprland-toplevel-export-v1 rather
// than KWin's screencasting D-Bus interface, so the request is not answered
// yet (ScreencastingRequest::nodeId stays 0). This item therefore reports
// itself as having nothing to show, and the dock's Loader falls through to the
// application icon — which is what Main.qml already does when a preview is
// unavailable.
//
// Wiring this up for real means asking xdg-desktop-portal-hyprland for a
// window stream and feeding the resulting node id to a real PipeWire sink.

import QtQuick

Item {
    id: source

    // kpipewire's API surface, as the dock uses it.
    property int nodeId: 0
    property bool usingDmaBuf: false
    property size streamSize: Qt.size(0, 0)

    // Tells the dock there is no preview, without it having to special-case us.
    readonly property bool ready: false

    visible: false
}
