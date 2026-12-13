# MangoOS Hypr

**The mac look, better gaming — now without Plasma.**

An Arch-based, installable live ISO that reproduces the
[MangoOS](https://github.com/cuadra8998/MangoOS) desktop on
[Hyprland](https://hypr.land) instead of KDE Plasma.

> **Status: scaffold, never booted.** The build system, ISO profile, Hyprland
> session, Quickshell shell and packaging are all written, but nothing here has
> been run — it was built on a Windows machine with no Linux available. Expect
> the first CI build to need fixes.
>
> See [Port status](#port-status) for what ports and what does not, and
> [docs/PORTING.md](docs/PORTING.md) for the ordered list of what is left to
> do and which parts are most likely to break first.

## Why this exists

MangoOS is Bazzite (atomic Fedora) + macOS Tahoe Liquid KDE, shipped as a
container image you rebase onto. That gives you the look, but:

- it is Plasma, so you carry KWin, plasmashell, Baloo and KDE's session stack;
- the Liquid Glass look leans on blur-heavy KWin effects, which is exactly the
  kind of thing that costs frames on an older laptop;
- there is no ISO — you need an existing Bazzite install to rebase from.

MangoOS Hypr rebuilds the same visual identity on a Hyprland session, on Arch,
and ships it as an ISO you can flash and install.

## Architecture

| Layer | Choice | Why |
| --- | --- | --- |
| Base | Arch Linux (`archiso`) | Newest Mesa and Hyprland; Hyprland is a first-class citizen here, not a layered extra. |
| Kernel | `linux-zen` | Low-latency scheduling, official repo, no third-party trust needed. Swap to `linux-cachyos` later if you add the CachyOS repos. |
| Session | Hyprland | Direct scanout for fullscreen games, no compositor effects in the hot path. |
| Shell | [Quickshell](https://quickshell.org) | QML, same language as the Tahoe plasmoids, so the menu bar / Control Center / Launchpad can be ported rather than reinvented. In `extra` as `quickshell`. |
| Dock, Finder, Settings | MangoOS's own Qt6/KF6 apps | Ported from the MangoOS repo — they are plain Qt, not plasmoids. |
| Installer | Calamares | Graphical install from the live session. |
| ISO build | GitHub Actions | `mkarchiso` needs privileged Linux; your machine is Windows. |

## Port status

What the MangoOS look is actually made of, and where each piece landed.

### Ports cleanly — plain Qt, no Plasma

| Piece | Notes |
| --- | --- |
| **Finder** (`apps/finder`) | Qt6 + KF6 KIO/Solid + `org.kde.layershell`. Layer-shell works on Hyprland, so the desktop-icon layer and the file manager both run as-is. |
| **System Settings** (`apps/system-settings`) | Qt6 + KF6 KCMUtils. The app shell and most pages port; pages that embed Plasma KCMs need Hyprland equivalents (see below). |
| **Plymouth boot splash** | `desktop/plymouth/MangoOS` is a plain Plymouth script theme. Copied verbatim. |
| **Startup chime** | systemd unit + wav. Copied verbatim. |
| **Terminal branding** | fastfetch config, MOTD, logo, tips. Copied verbatim. |
| **Kvantum theme, icons, cursors, fonts, wallpapers, sounds, GTK theme** | From `src/offline/` in the Tahoe repo. All desktop-agnostic. |

### Needs rewriting — Plasma-only

| Piece | What it is on MangoOS | Replacement here |
| --- | --- | --- |
| **Menu bar** | Plasma panel + `org.kde.mac.tahoe.liquid.globalmenu` and friends | Quickshell top bar (`shell/`) |
| **Control Center** | `…controlcenter` plasmoid | Quickshell panel, porting the Tahoe QML and `ControlStyle.js` |
| **Launchpad / Spotlight** | `org.mangoos.spotlight` plasmoid | Quickshell overlay |
| **Menu bar applets** (wifi, bluetooth, battery, taskmanager) | plasmoids | Quickshell modules over NetworkManager / BlueZ / UPower D-Bus |
| **Lock screen** | `kscreenlocker` + `lockscreen-patch.py` | `hyprlock`, porting `MangoClock.qml`'s layout |
| **Login greeter** | `plasma-login` + `login-greeter.py` | SDDM with a MangoOS theme |
| **Glass / rounded corners** | KWin acrylic + rounded-corner effects | Hyprland native `blur` + `rounding` |

### Does not port

| Piece | Why |
| --- | --- |
| **Genie minimize effect** (`effects/mangoos-genie`) | A KWin effect plugin, written against KWin's internal effect API. Hyprland has no equivalent plugin surface for warping a window into the dock. Hyprland's own `minimize` animation is the closest you get. |
| **Plasma Activities** | No Hyprland concept maps to it; the dock's `ActivityInfo` is stubbed. |
| **Global menu (app menus in the bar)** | Depends on Plasma's `appmenu` D-Bus registrar plus GTK/Qt exporters. Qt apps can still export via `dbusmenu`, but coverage off Plasma is thin. Tracked, not solved. |

### The one real blocker: the dock's window list

MangoOS's dock reads running windows through `org.kde.taskmanager`
(`TasksModel`, `VirtualDesktopInfo`, `ActivityInfo`) and draws live previews
with `kpipewire`'s `ScreencastingRequest` + `PipeWireSourceItem`.

Both are KWin-specific. KWin implements `org_kde_plasma_window_management` and
deliberately does *not* implement the wlroots foreign-toplevel protocols;
Hyprland is the other way round. So the model has to be replaced.

This repo replaces it with `mangoos-hypr-taskmodel`: a drop-in QML module
registered as `org.kde.taskmanager` that is backed by **Hyprland's IPC socket**
(`.socket.sock` for queries, `.socket2.sock` for events) rather than by a
Wayland protocol. Hyprland IPC gives windows *and* workspaces in one source,
which covers `TasksModel` and `VirtualDesktopInfo` together, and it avoids the
single-client limitation that both foreign-toplevel protocols have.

Live thumbnails fall back to application icons for now; the path forward is
`hyprland-toplevel-export-v1` via `xdg-desktop-portal-hyprland`.

## Will this actually game better?

Partly, and it is worth being straight about where the wins come from.

- **Real win: idle footprint.** A Hyprland session with a Quickshell bar sits
  around 400–600 MB against Plasma's ~1 GB, and runs far fewer background
  services (no Baloo, no KWin effect chain, no plasmashell).
- **Real win: no blur in the hot path.** The Liquid Glass look is expensive.
  Here the blur is Hyprland's, it is config-controlled, and
  `misc:no_direct_scanout = false` plus fullscreen means the compositor hands
  the game's buffer straight to the display during gameplay.
- **Smaller than you'd hope: the compositor itself.** Plasma 6 on Wayland also
  does direct scanout, and a fullscreen game largely idles the compositor
  either way. If MangoOS stutters today, the likely culprits are the blur
  effects, Baloo indexing and the hybrid-GPU setup — not the fact that it is
  Plasma.
- **The trap to avoid:** reimplementing the same heavy blur on Hyprland buys
  you nothing. `hyprland.conf` here ships blur tuned down and a
  `gamemode`-triggered toggle that kills it outright while a game runs.

The bigger gaming levers are the kernel, Mesa version, VRR and gamescope —
all of which this gets from Arch.

## Building

You do not build this locally on Windows. Push to GitHub and the workflow in
`.github/workflows/build-iso.yml` builds the ISO and attaches it to the run as
a build artifact (~3 GiB, which is past GitHub's 2 GiB limit for release
assets — see the comment in that workflow).

Builds on `main` are also uploaded to SourceForge for a public, login-free
download, once the repository has an `SF_SSH_KEY` secret and an `SF_USER`
variable (optionally `SF_PROJECT`, default `mangoos-hypr`). Without them that
step is skipped, not failed.

On a Linux box, the same thing runs as:

```bash
./scripts/build-packages.sh    # builds our PKGBUILDs into a local pacman repo
sudo ./scripts/build-iso.sh    # overlays our profile onto releng, runs mkarchiso
```

Output lands in `out/`.

## Licensing and credit

The Tahoe shell is **GPL-3.0**, and the Quickshell rewrite in `shell/` is a
derivative of its QML — porting it to another toolkit does not change that.
So this repo is GPL-3.0 ([LICENSE](LICENSE)), every ported file keeps its
`SPDX-License-Identifier` and its provenance header, and the credits below are
not optional. [NOTICE](NOTICE) records which files came from where.

- [macOS Tahoe Liquid KDE](https://github.com/lestercorderomurillo/macos-tahoe-liquid-kde)
  by Lester Cordero Murillo (GPL-3.0) — the visual identity, the plasmoid QML
  the shell is ported from, and the icon, cursor, Kvantum and wallpaper assets.
- [MangoOS](https://github.com/cuadra8998/MangoOS) by cuadra8998 — the dock,
  Finder and System Settings apps, the Plymouth theme, chime and branding.
- [Hyprland](https://hypr.land), [Quickshell](https://quickshell.org),
  [Arch Linux](https://archlinux.org).

MangoOS Hypr is an unofficial fan project, not affiliated with Apple, the Tahoe
Liquid KDE project, Hyprland or Arch Linux.
