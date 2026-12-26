#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

# Assembles the Tilanux live installation ISO with live-build.
#
#   ./build.sh [NAME]                     # NAME defaults to tilanux-<arch>
#   TILANUX_ARCHIVE_URL=http://... ./build.sh
#
# The desktop comes from the Tilanux APT archive named in
# config/archives/tilanux.list.chroot — the public archive at
# https://tilanux.github.io/apt. Its keyring package is fetched
# from the archive itself, verified by apt against the keyring committed in
# this repository, and placed in config/archives/, where live-build
# installs it into the chroot before the archive's source is first used.
# The list is chroot-only; the installed system's Tilanux source is the
# deb822 file the tilanux-system metapackage ships, Signed-By the same
# keyring. TILANUX_ARCHIVE_URL builds against another signed archive
# instead. The base system is Debian 13 trixie.
set -euo pipefail

if [[ $EUID -ne 0 ]]; then
    echo "This script must be run as root." >&2
    exit 1
fi

cd "$(dirname "$0")"

ARCH="$(dpkg --print-architecture)"
# A BIOS-bootable hybrid image exists only for amd64; arm64 boots UEFI alone.
if [[ "$ARCH" == amd64 ]]; then
    IMAGE=iso-hybrid
    OPTIONS=()
    ISO="live-image-$ARCH.hybrid.iso"
else
    IMAGE=iso
    OPTIONS=(--bootloaders grub-efi)
    ISO="live-image-$ARCH.iso"
fi

NAME="${1:-tilanux-$ARCH}"
VERSION="${TILANUX_VERSION:-}"

ARCHIVE_LIST="config/archives/tilanux.list.chroot"
ARCHIVE_KEYRING="tilanux-archive-keyring.gpg"

archive_url() {
    awk '$1 == "deb" { if ($2 ~ /^\[/) print $3; else print $2; exit }' "$ARCHIVE_LIST"
}
archive_suite() {
    awk '$1 == "deb" { if ($2 ~ /^\[/) print $4; else print $3; exit }' "$ARCHIVE_LIST"
}

# A build-time archive address: the chroot-only list is rewritten to it, so
# the ISO is built against exactly the archive the caller prepared, while
# the installed system keeps the public source the metapackage ships.
if [[ -n "${TILANUX_ARCHIVE_URL:-}" ]]; then
    suite="$(archive_suite)"
    echo "Building against $TILANUX_ARCHIVE_URL (suite $suite) instead of the published archive."
    printf 'deb [signed-by=/usr/share/keyrings/tilanux-archive-keyring.gpg] %s %s main\n' \
        "$TILANUX_ARCHIVE_URL" "$suite" > "$ARCHIVE_LIST"
fi

# The archive's keyring package, for live-build to install into the chroot
# before its first apt update. It is fetched from the archive itself, its
# InRelease verified against the keyring committed in this repository, so
# the chroot's package phase is Signed-By-verified from the very start.
if ! ls config/archives/*.deb >/dev/null 2>&1; then
    echo "Fetching the archive keyring package from $(archive_url)."
    work="$(mktemp -d)"
    keyring="$(pwd)/config/archives/$ARCHIVE_KEYRING"
    [[ -f "$keyring" ]] || {
        echo "Error: the committed archive keyring is missing: $keyring" >&2
        exit 1
    }
    # apt verifies signatures as its unprivileged _apt user: the keyring
    # must be world-readable along its whole path.
    chmod 755 "$work"
    cp "$keyring" "$work/$ARCHIVE_KEYRING"
    chmod 644 "$work/$ARCHIVE_KEYRING"
    printf 'deb [signed-by=%s/%s] %s %s main\n' \
        "$work" "$ARCHIVE_KEYRING" "$(archive_url)" "$(archive_suite)" \
        > /etc/apt/sources.list.d/tilanux-keyring-fetch.list
    apt-get update
    (cd config/archives && apt-get download tilanux-archive-keyring)
    rm -f /etc/apt/sources.list.d/tilanux-keyring-fetch.list
    rm -rf "$work"
fi

lb clean --purge || true

lb config \
    --mode debian \
    --distribution trixie \
    --architecture "$ARCH" \
    --binary-image "$IMAGE" \
    "${OPTIONS[@]}" \
    --archive-areas "main contrib non-free-firmware" \
    --apt-recommends false \
    --debootstrap-options "--include=ca-certificates" \
    --bootappend-live "boot=live components quiet loglevel=3 splash plymouth.force-scale=1 vt.global_cursor_default=0 username=tilanux hostname=tilanux nouveau.atomic=1" \
    --iso-application "Tilanux${VERSION:+ $VERSION}" \
    --iso-publisher "Tilanux; https://tilanux.github.io/" \
    --iso-volume "Tilanux${VERSION:+ $VERSION} $ARCH"

lb build

if [[ ! -f "$ISO" ]]; then
    echo "Expected ISO was not produced: $ISO" >&2
    exit 1
fi

mv "$ISO" "$NAME.iso"
if [[ -f "live-image-$ARCH.packages" ]]; then
    mv "live-image-$ARCH.packages" "$NAME.packages"
fi

echo "==> $NAME.iso"
