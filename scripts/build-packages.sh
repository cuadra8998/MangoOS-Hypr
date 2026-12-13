#!/usr/bin/env bash
# Build everything in packages/ into a local pacman repo at out/repo.
#
# makepkg refuses to run as root, so when invoked as root this re-runs the
# build steps as the `builder` user (CI containers run as root).
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${OUT:-$HERE/out/repo}"
# Order matters: mangoos-hypr-taskmodel is a build dependency of the dock.
PKGS=(
    mangoos-theme
    mangoos-hypr-taskmodel
    mangoos-dock
    mangoos-finder
    mangoos-system-settings
    mangoos-shell
    mangoos-hypr-session
)

if [[ $EUID -eq 0 ]]; then
    echo "==> Running as root; setting up a build user"
    pacman -Sy --noconfirm --needed base-devel git
    id builder &>/dev/null || useradd -m builder
    echo 'builder ALL=(ALL) NOPASSWD: ALL' >/etc/sudoers.d/builder
    chown -R builder "$HERE"
    exec sudo -u builder --preserve-env=OUT "${BASH_SOURCE[0]}" "$@"
fi

mkdir -p "$OUT"

for pkg in "${PKGS[@]}"; do
    dir="$HERE/packages/$pkg"
    [[ -d "$dir" ]] || { echo "!! skipping $pkg (no PKGBUILD dir)"; continue; }
    echo "==> Building $pkg"
    (
        cd "$dir"
        # Packages built earlier are dependencies of later ones.
        makepkg --syncdeps --noconfirm --cleanbuild --force \
                --nocheck PKGDEST="$OUT"
    )
    # Make what we just built installable for the next package's --syncdeps.
    repo-add --quiet "$OUT/mangoos.db.tar.zst" "$OUT"/*.pkg.tar.zst
    if ! grep -q '^\[mangoos\]' /etc/pacman.conf; then
        printf '\n[mangoos]\nSigLevel = Never\nServer = file://%s\n' "$OUT" \
            | sudo tee -a /etc/pacman.conf >/dev/null
    fi
    sudo pacman -Sy --noconfirm
done

AUR_LIST="$HERE/packages/aur-packages.txt"
if [[ -f "$AUR_LIST" ]]; then
    echo "==> Building AUR packages"
    aurdir="$(mktemp -d)"
    while read -r pkg; do
        [[ -z "$pkg" || "$pkg" == \#* ]] && continue
        echo "==> AUR: $pkg"
        # An AUR build failing must not take the whole ISO down: build-iso.sh
        # drops whatever is still unresolvable at ISO time.
        (
            git clone --depth 1 "https://aur.archlinux.org/${pkg}.git" "$aurdir/$pkg"
            cd "$aurdir/$pkg"
            makepkg --syncdeps --noconfirm --cleanbuild --force --nocheck \
                    PKGDEST="$OUT"
        ) || echo "!! AUR package $pkg failed to build; continuing" >&2
        repo-add --quiet "$OUT/mangoos.db.tar.zst" "$OUT"/*.pkg.tar.zst || true
        sudo pacman -Sy --noconfirm || true
    done <"$AUR_LIST"
    rm -rf "$aurdir"
fi

echo
echo "==> Repo ready at $OUT"
ls -1 "$OUT"
