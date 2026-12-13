#!/usr/bin/env bash
# shellcheck disable=SC2034
# MangoOS Hypr live/install medium.
# Overlaid onto Arch's releng profile by scripts/build-iso.sh.

iso_name="mangoos-hypr"
# ISO9660 volume ids: uppercase, alnum and underscore, 32 chars max.
iso_label="MANGOOS_$(date --date="@${SOURCE_DATE_EPOCH:-$(date +%s)}" +%Y%m)"
iso_publisher="MangoOS <https://github.com/cuadra8998/MangoOS>"
iso_application="MangoOS Hypr Live/Install Medium"
iso_version="$(date --date="@${SOURCE_DATE_EPOCH:-$(date +%s)}" +%Y.%m.%d)"
# Keep "arch": releng's bootloader configs resolve payload paths through it.
install_dir="arch"
buildmodes=('iso')
bootmodes=('bios.syslinux.mbr' 'bios.syslinux.eltorito'
           'uefi-ia32.systemd-boot.esp' 'uefi-x64.systemd-boot.esp'
           'uefi-ia32.systemd-boot.eltorito' 'uefi-x64.systemd-boot.eltorito')
arch="x86_64"
pacman_conf="pacman.conf"
airootfs_image_type="squashfs"
# zstd over xz: a desktop ISO is large, and this cuts build time a lot while
# staying close on size and decompressing far faster at boot.
airootfs_image_tool_options=('-comp' 'zstd' '-Xcompression-level' '19' '-b' '1M')
bootstrap_tarball_compression=('zstd' '-c' '-T0' '--auto-threads=logical' '--long' '-19')
file_permissions=(
  ["/etc/shadow"]="0:0:400"
  ["/etc/gshadow"]="0:0:400"
  ["/root"]="0:0:750"
  ["/root/.automated_script.sh"]="0:0:755"
  ["/usr/local/bin/choose-mirror"]="0:0:755"
  ["/usr/local/bin/Installation_guide"]="0:0:755"
  ["/usr/local/bin/livecd-sound"]="0:0:755"
  ["/usr/local/bin/mangoos-install"]="0:0:755"
  # mangoos-gamemode-blur is not here: the mangoos-hypr-session package owns
  # it, and installs it to /usr/bin already executable.
  # sudo refuses to read a sudoers file that is group- or world-writable, and
  # ignores one that is not mode 0440 — get this wrong and the live user
  # cannot run the installer at all.
  ["/etc/sudoers.d/10-mangoos-live"]="0:0:440"
)
