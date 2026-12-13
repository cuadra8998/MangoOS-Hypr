// SPDX-License-Identifier: GPL-3.0-or-later
// MangoOS Hypr shell: the menu bar, Control Center and Launchpad.
//
// On MangoOS these are Plasma plasmoids
// (org.kde.mac-tahoe-liquid-kde.controlcenter, …globalmenu, …wifi, …battery,
// and org.mangoos.spotlight) running inside plasmashell. None of that loads
// outside Plasma, so they are rebuilt here as one Quickshell shell. The QML
// is ported from those plasmoids; see Theme.qml for the provenance notice.
//
// Run with:  quickshell -c mangoos

import QtQuick
import Quickshell
import Quickshell.Io

ShellRoot {
    id: root

    // Single instances: they appear over whichever monitor has focus.
    ControlCenter { id: controlCenter }
    Launchpad { id: launchpad }

    // One menu bar per monitor, like macOS.
    Variants {
        model: Quickshell.screens
        delegate: Bar {
            screen: modelData
            controlCenterPanel: controlCenter
            launchpadPanel: launchpad
        }
    }

    // --- IPC ------------------------------------------------------------
    // Lets hyprland.conf's keybinds drive the shell, e.g.
    //   quickshell -c mangoos ipc call launchpad toggle
    IpcHandler {
        target: "launchpad"
        function toggle(): void { launchpad.visible = !launchpad.visible; }
        function open(): void { launchpad.visible = true; }
        function close(): void { launchpad.visible = false; }
    }

    IpcHandler {
        target: "controlcenter"
        function toggle(): void { controlCenter.visible = !controlCenter.visible; }
        function close(): void { controlCenter.visible = false; }
    }

    IpcHandler {
        target: "appearance"
        function dark(): void { Theme.dark = true; }
        function light(): void { Theme.dark = false; }
        function toggle(): void { Theme.dark = !Theme.dark; }
    }

}
