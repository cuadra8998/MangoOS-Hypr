# What is left to do

The scaffold boots a Hyprland session with MangoOS's dock, Finder, System
Settings, branding, boot splash and chime, plus a Quickshell menu bar, Control
Center and Launchpad. This is the list of what is still missing or unverified,
roughly in the order worth doing.

## Must do before the ISO is trustworthy

1. **Boot it.** Nothing here has been run — there was no Linux machine in the
   loop. Expect the first build to fail on something small. The likeliest
   candidates, in order:
   - The live user. `sysusers` + `tmpfiles` creating `liveuser` and seeding
     `/etc/skel` into its home is the least-tested part of the profile. If
     SDDM shows a login prompt with no users, that is this.
   - Kvantum and GTK theme names. `archiso/airootfs/etc/skel/.config/Kvantum/kvantum.kvconfig`
     says `MacTahoeLiquidDark` and the GTK config says `MacTahoe-Dark`. The
     real directory names come from Tahoe's `src/offline/kvantum` and
     `src/offline/gtk`; check what `mangoos-theme` actually installed under
     `/usr/share/Kvantum` and `/usr/share/themes` and correct both files.
   - The icon and cursor theme name (`macOS`), same reasoning.
   - `calamares` building from the AUR. If it fails the ISO still ships
     `archinstall`, and `mangoos-install` falls back to it.

2. **Check the dock's window list.** This is the port's riskiest piece. Open a
   few apps and confirm they appear, group, activate, minimise and close.
   `mangoos-hypr-taskmodel` reimplements `org.kde.taskmanager` over Hyprland's
   IPC; the dock's QML was not modified, so any mismatch shows up as empty or
   wrong dock entries.

3. **Confirm the dock does not eat clicks.** `ControlGlass` sets the window's
   input mask, and the dock is a screen-wide layer surface. If the bottom strip
   of the screen stops responding, `taskmodel/src/controlglass.cpp` is where to
   look.

## Fidelity gaps against MangoOS on Plasma

4. **The global menu.** MangoOS shows the focused app's File/Edit/View menus in
   the bar. That needs a D-Bus `com.canonical.AppMenu.Registrar` implementation
   plus the GTK and Qt exporters; Plasma ships the registrar, Hyprland has
   nothing. Qt apps can export via `dbusmenu` and GTK apps via
   `unity-gtk-module`, but coverage will be patchy. Currently the bar shows the
   app name only.

5. **Live dock previews.** `ScreencastingRequest` returns node id 0, so hovering
   a dock icon shows the app icon rather than a thumbnail. The route is
   `hyprland-toplevel-export-v1` through `xdg-desktop-portal-hyprland`, feeding
   a real PipeWire node into `PipeWireSourceItem.qml`.

6. **The login screen.** MangoOS patches `plasma-login` so the login screen
   matches the lock screen. Here SDDM uses its own theme. An SDDM Wayland theme
   built to match `hyprlock.conf` would close this.

7. **System Settings pages that write Plasma config.** Displays, Keyboard,
   Mouse, Trackpad, Focus, Lock Screen, Dock and Menu Bar all read and write
   `kwinrc`, `kscreenlockerrc` or the plasmoid config. On Hyprland those
   settings live in `~/.config/hypr/*.conf`. Each page needs a Hyprland
   backend; `hyprctl keyword` can apply changes live, and writing the config
   file makes them persist.

8. **Notifications.** `mako` is installed and is what the Control Center's
   Focus toggle talks to, but it does not look like macOS. A Quickshell
   notification layer would match the rest of the shell.

## Will not be ported

9. **The Genie minimize effect.** `effects/mangoos-genie` is a KWin effect
   plugin written against KWin's internal effect API — it warps a window's
   texture into the dock icon. Hyprland has no plugin surface for that, and its
   plugin API cannot express the deformation. The session uses a fast
   scale-down instead. This is the one piece of the MangoOS look that is
   genuinely gone.

10. **Plasma Activities.** No Hyprland equivalent; `ActivityInfo` is a stub.

## Performance work worth doing once it boots

11. **Measure before tuning.** `hyprctl` will not tell you where frames go.
    Compare idle RSS (`systemd-cgtop`, `btop`) against the Plasma build, and
    use `mangohud` for in-game numbers.

12. **Blur passes.** `decoration:blur:size = 4` and `passes = 2` are a guess at
    a sensible default, not a measured one. On a weak iGPU, `passes = 1` is
    noticeably cheaper and barely different to look at.

13. **Consider the CachyOS repos** for `linux-cachyos` if `linux-zen` is not
    enough. That means trusting a third-party repo and its keys, which is why
    the scaffold does not do it by default.
