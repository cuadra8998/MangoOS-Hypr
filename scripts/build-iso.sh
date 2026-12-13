#!/usr/bin/env bash
# Build the MangoOS Hypr ISO.
#
# Strategy: never hand-maintain bootloader configs. Copy Arch's own `releng`
# profile (which is kept correct upstream), overlay our changes on top, point
# pacman at our local package repo, then run mkarchiso.
#
# Needs: root, archiso, and a privileged container if you run it in CI
# (mkarchiso uses loop devices and mount).
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RELENG=/usr/share/archiso/configs/releng
WORK="${WORK:-/tmp/mangoos-iso-work}"
PROFILE="${PROFILE:-/tmp/mangoos-profile}"
OUT="${OUT:-$HERE/out}"
REPO_DIR="${REPO_DIR:-$HERE/out/repo}"
# The kernel package in archiso/packages.x86_64. The boot menus are rewritten
# to it below, so changing kernels means changing both.
KERNEL="${KERNEL:-linux-zen}"

[[ $EUID -eq 0 ]] || { echo "build-iso.sh must run as root (mkarchiso needs it)." >&2; exit 1; }
[[ -d "$RELENG" ]] || { echo "archiso is not installed ($RELENG missing)." >&2; exit 1; }

echo "==> Starting from Arch's releng profile"
rm -rf "$PROFILE"
cp -r "$RELENG" "$PROFILE"

echo "==> Overlaying MangoOS Hypr"
# airootfs, packages.x86_64, pacman.conf and profiledef.sh all come from us.
cp -r "$HERE/archiso/." "$PROFILE/"

# Our own packages, built by build-packages.sh, are served from a file:// repo.
if [[ -d "$REPO_DIR" && -f "$REPO_DIR/mangoos.db.tar.zst" ]]; then
    echo "==> Adding the local mangoos repo"
    cp -r "$REPO_DIR" "$PROFILE/mangoos-repo"
    cat >>"$PROFILE/pacman.conf" <<EOF

[mangoos]
SigLevel = Never
Server = file://$PROFILE/mangoos-repo
EOF
else
    echo "!! No local repo at $REPO_DIR — run scripts/build-packages.sh first." >&2
    echo "!! Building without the MangoOS packages (plain Hyprland ISO)." >&2
    sed -i '/^mangoos-/d' "$PROFILE/packages.x86_64"
fi

echo "==> Enabling the services the live session needs"
# Done here rather than committed as symlinks: the repo has to stay usable on
# a filesystem that does not do symlinks, and git on Windows would check these
# out as plain text files.
enable_unit() {   # enable_unit <unit> <target>
    local unit="$1" target="$2"
    mkdir -p "$PROFILE/airootfs/etc/systemd/system/${target}.wants"
    ln -sf "/usr/lib/systemd/system/${unit}" \
        "$PROFILE/airootfs/etc/systemd/system/${target}.wants/${unit}"
}

# SDDM is wired in as display-manager.service, which is how systemd starts it.
ln -sf /usr/lib/systemd/system/sddm.service \
    "$PROFILE/airootfs/etc/systemd/system/display-manager.service"
enable_unit NetworkManager.service multi-user.target
enable_unit bluetooth.service multi-user.target
enable_unit mangoos-startup-chime.service sysinit.target

echo "==> Checking every package resolves"
# A package that pacman cannot find kills mkarchiso halfway through a long
# build. Drop unresolvable ones with a loud warning instead: the ISO stays
# buildable, and the log says exactly what is missing.
pacman -Sy --config "$PROFILE/pacman.conf" >/dev/null
missing=()
while read -r pkg; do
    [[ -z "$pkg" || "$pkg" == \#* ]] && continue
    pacman -Sp --config "$PROFILE/pacman.conf" "$pkg" &>/dev/null || missing+=("$pkg")
done <"$PROFILE/packages.x86_64"
if ((${#missing[@]})); then
    printf '!! Not available, dropping from the ISO: %s\n' "${missing[*]}" >&2
    for pkg in "${missing[@]}"; do
        sed -i "/^${pkg}\$/d" "$PROFILE/packages.x86_64"
    done
fi

echo "==> Pointing the boot menus at the $KERNEL kernel"
# releng boots the stock `linux` kernel; we ship $KERNEL instead. Its boot
# entries name /boot/vmlinuz-linux and initramfs-linux.img, and systemd-boot
# silently hides an entry whose kernel file is missing — which left a menu of
# just memtest86+ and "Reboot into firmware". Rewrite the file names, and swap
# releng's mkinitcpio preset for one that builds the archiso initramfs for
# $KERNEL.
find "$PROFILE/efiboot" "$PROFILE/syslinux" "$PROFILE/grub" -type f 2>/dev/null \
    -exec sed -i -E "s#vmlinuz-linux([^-a-z]|\$)#vmlinuz-${KERNEL}\1#g; s#initramfs-linux\.img#initramfs-${KERNEL}.img#g" {} +
presets="$PROFILE/airootfs/etc/mkinitcpio.d"
if [[ -f "$presets/linux.preset" ]]; then
    sed -e "s#vmlinuz-linux#vmlinuz-${KERNEL}#g; s#initramfs-linux\.img#initramfs-${KERNEL}.img#g" \
        "$presets/linux.preset" >"$presets/${KERNEL}.preset"
    rm "$presets/linux.preset"
fi
if grep -rqE 'vmlinuz-linux([^-a-z]|$)|initramfs-linux\.img' "$PROFILE/efiboot" "$PROFILE/syslinux" "$PROFILE/grub" "$presets" 2>/dev/null; then
    echo "!! Boot configs still name the stock kernel:" >&2
    grep -rnE 'vmlinuz-linux([^-a-z]|$)|initramfs-linux\.img' "$PROFILE/efiboot" "$PROFILE/syslinux" "$PROFILE/grub" "$presets" >&2
    exit 1
fi

echo "==> Rebranding the boot menus"
# releng's entries say "Arch Linux"; the ISO should say MangoOS. The configs
# keep their %PLACEHOLDER% tokens, which mkarchiso substitutes.
find "$PROFILE/efiboot" "$PROFILE/syslinux" "$PROFILE/grub" -type f 2>/dev/null \
    -exec sed -i 's/Arch Linux install medium/MangoOS Hypr/g; s/Arch Linux (/MangoOS Hypr (/g' {} +

echo "==> Running mkarchiso"
mkdir -p "$OUT"
rm -rf "$WORK"
mkarchiso -v -r -w "$WORK" -o "$OUT" "$PROFILE"

echo "==> Checking the ISO carries the kernel its menus boot"
# A green build is not a bootable ISO: the last one built fine and had no
# boot entry. Fail here instead of on someone's laptop.
iso="$(ls -t "$OUT"/*.iso | head -n1)"
listing="$(bsdtar -tf "$iso")"
entries="$(mktemp -d)"
bsdtar -xf "$iso" -C "$entries" loader/entries
checked=0
for conf in "$entries"/loader/entries/*archiso-linux*.conf; do
    while read -r key path _; do
        [[ "$key" == linux || "$key" == initrd ]] || continue
        grep -qx "${path#/}" <<<"$listing" \
            || { echo "!! $(basename "$conf") boots $path, which is not on the ISO" >&2; exit 1; }
        checked=$((checked + 1))
    done <"$conf"
done
rm -rf "$entries"
((checked > 0)) || { echo "!! No live boot entry found on the ISO" >&2; exit 1; }
echo "    every live boot entry's kernel and initramfs is on the ISO ($checked files)"

echo
echo "==> Done:"
ls -lh "$OUT"/*.iso
