#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Assembles the Tilanux installation ISO: two SquashFS images built from
# separate package selections of the same signed archives, on one hybrid
# BIOS and UEFI medium.
#
#   TILANUX_REVISION=<commit> ./build.sh [NAME]   # NAME defaults to tilanux-<arch>
#   TILANUX_ARCHIVE_URL=http://... TILANUX_REVISION=<commit> ./build.sh
#
# 1. The system payload, system/filesystem.squashfs: the operating system the
#    installer deploys. debootstrap and APT install system/packages.list and
#    the hardware lists into a clean root; nothing of the installation
#    environment is ever installed into it, so nothing is removed from it.
#    Build-time state (the build's archive source, APT lists and caches, the
#    machine identity, logs) is not left in it.
# 2. The offline pool, system/offline-pool: the boot loader packages of
#    system/offline-pool.list with the dependencies the payload lacks, as an
#    APT repository the installer adds them from without a network.
# 3. The payload manifest, system/payload.manifest, in the format
#    Distribution/Installer/service/PayloadVerification.h defines: the
#    payload's SHA-256 and size, its kernel package and version, and the
#    source revision TILANUX_REVISION.
# 4. The installation environment, live/filesystem.squashfs, and the medium:
#    live-build installs config/package-lists (tilanux-installation-environment,
#    live-boot and the same hardware lists), boots it with live-boot, and puts
#    the system payload beside /live (config/hooks/normal/0300-system-payload).
#
# Both payloads install packages from the Tilanux archive named in
# config/archives/tilanux.list.chroot, the public archive at
# https://tilanux.github.io/apt, and Debian 13 trixie from DEBIAN_MIRROR and
# DEBIAN_SECURITY_MIRROR. The archive's keyring package is fetched from the
# archive itself, verified by apt against the keyring committed in this
# repository, and placed in config/archives/, where live-build installs it
# into the environment before the archive's source is first used; the system
# payload's build source is Signed-By the committed keyring. Neither build
# source stays in a payload: the system payload's Tilanux source is the deb822
# file the tilanux-system metapackage ships, Signed-By the same keyring.
# TILANUX_ARCHIVE_URL builds against another signed archive instead.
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
REVISION="${TILANUX_REVISION:-}"
if [[ ! "$REVISION" =~ ^[0-9a-f]{40}$ ]]; then
    echo "TILANUX_REVISION must name the source commit: 40 lower-case hexadecimal digits." >&2
    exit 1
fi
for tool in debootstrap mksquashfs apt-ftparchive lb findmnt; do
    command -v "$tool" >/dev/null || {
        echo "Missing build tool: $tool" >&2
        exit 1
    }
done
DISTRIBUTION=trixie
AREAS="main contrib non-free-firmware"
DEBIAN_MIRROR=http://deb.debian.org/debian
DEBIAN_SECURITY_MIRROR=http://security.debian.org/debian-security
DEBIAN_KEYRING=/usr/share/keyrings/debian-archive-keyring.gpg
ARCHIVE_LIST="config/archives/tilanux.list.chroot"
ARCHIVE_KEYRING="tilanux-archive-keyring.gpg"
# The system payload's working directory: its root while it is built, then
# the medium's system/ directory that the binary hook links into the image.
PAYLOAD_WORK="$(pwd)/system-payload"
ROOT="$PAYLOAD_WORK/rootfs"
MEDIUM_SYSTEM="$PAYLOAD_WORK/medium/system"
archive_url() {
    awk '$1 == "deb" { if ($2 ~ /^\[/) print $3; else print $2; exit }' "$ARCHIVE_LIST"
}
archive_suite() {
    awk '$1 == "deb" { if ($2 ~ /^\[/) print $4; else print $3; exit }' "$ARCHIVE_LIST"
}
# The packages of live-build-style package lists for this architecture:
# comments and blank lines skipped, "#if ARCHITECTURES a b" ... "#endif"
# sections kept only for a listed architecture. Any other conditional or
# command line fails, rather than being read differently than live-build
# reads it.
list_packages() {
    awk -v arch="$ARCH" '
        /^#if / {
            if ($2 != "ARCHITECTURES" || open) { bad = FILENAME ": " $0; exit 1 }
            open = 1; skip = 1
            for (i = 3; i <= NF; i++) if ($i == arch) skip = 0
            next
        }
        /^#endif/ { open = 0; skip = 0; next }
        /^#nif / || /^!/ { bad = FILENAME ": " $0; exit 1 }
        /^#/ || NF == 0 { next }
        !skip { for (i = 1; i <= NF; i++) print $i }
        END { if (bad != "") { print "Unsupported package list line: " bad > "/dev/stderr"; exit 1 } }
    ' "$@"
}
# A build-time archive address: the chroot-only list is rewritten to it, so
# both payloads are built against exactly the archive the caller prepared,
# while the installed system keeps the public source the metapackage ships.
if [[ -n "${TILANUX_ARCHIVE_URL:-}" ]]; then
    suite="$(archive_suite)"
    echo "Building against $TILANUX_ARCHIVE_URL (suite $suite) instead of the published archive."
    printf 'deb [signed-by=/usr/share/keyrings/tilanux-archive-keyring.gpg] %s %s main\n' \
        "$TILANUX_ARCHIVE_URL" "$suite" > "$ARCHIVE_LIST"
fi
COMMITTED_KEYRING="$(pwd)/config/archives/$ARCHIVE_KEYRING"
[[ -f "$COMMITTED_KEYRING" ]] || {
    echo "Error: the committed archive keyring is missing: $COMMITTED_KEYRING" >&2
    exit 1
}
# The archive's keyring package, for live-build to install into the
# environment before its first apt update. It is fetched from the archive
# itself, its InRelease verified against the keyring committed in this
# repository, so the environment's package phase is Signed-By-verified from
# the very start.
if ! ls config/archives/*.deb >/dev/null 2>&1; then
    echo "Fetching the archive keyring package from $(archive_url)."
    work="$(mktemp -d)"
    # apt verifies signatures as its unprivileged _apt user: the keyring
    # must be world-readable along its whole path.
    chmod 755 "$work"
    cp "$COMMITTED_KEYRING" "$work/$ARCHIVE_KEYRING"
    chmod 644 "$work/$ARCHIVE_KEYRING"
    printf 'deb [signed-by=%s/%s] %s %s main\n' \
        "$work" "$ARCHIVE_KEYRING" "$(archive_url)" "$(archive_suite)" \
        > /etc/apt/sources.list.d/tilanux-keyring-fetch.list
    apt-get update
    (cd config/archives && apt-get download tilanux-archive-keyring)
    rm -f /etc/apt/sources.list.d/tilanux-keyring-fetch.list
    rm -rf "$work"
fi

# --- The system payload ------------------------------------------------------

# Every mount below the payload's root, deepest first.
payload_mounts() {
    findmnt -rn -o TARGET | awk -v root="$ROOT/" 'index($0 "/", root) == 1' | sort -r
}
unmount_payload() {
    local target
    while read -r target; do
        umount "$target"
    done < <(payload_mounts)
    if [[ -n "$(payload_mounts)" ]]; then
        echo "File systems remain mounted below $ROOT:" >&2
        payload_mounts >&2
        return 1
    fi
}
trap 'unmount_payload || true' EXIT
in_payload() {
    chroot "$ROOT" /usr/bin/env -i \
        PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root LC_ALL=C.UTF-8 \
        DEBIAN_FRONTEND=noninteractive DEBCONF_NONINTERACTIVE_SEEN=true \
        "$@"
}
# Runs a hook, an executable file of this directory, inside the payload.
run_payload_hook() {
    echo "Running $1 in the system payload."
    install -m 755 "$1" "$ROOT/run/tilanux-image/hook"
    in_payload /run/tilanux-image/hook
    rm -f "$ROOT/run/tilanux-image/hook"
}

build_system_payload() {
    # A root left mounted by an interrupted build must not be deleted
    # through its mounts.
    if [[ -n "$(payload_mounts)" ]]; then
        echo "A previous build left file systems mounted below $ROOT." >&2
        exit 1
    fi
    rm -rf "$PAYLOAD_WORK"
    mkdir -p "$ROOT" "$MEDIUM_SYSTEM"

    echo "Bootstrapping the system payload (Debian $DISTRIBUTION, $ARCH)."
    debootstrap --arch="$ARCH" --components="${AREAS// /,}" --include=ca-certificates \
        --keyring="$DEBIAN_KEYRING" "$DISTRIBUTION" "$ROOT" "$DEBIAN_MIRROR"

    mount -t proc proc "$ROOT/proc"
    mount -t sysfs sysfs "$ROOT/sys"
    mount --bind /dev "$ROOT/dev"
    mount --bind /dev/pts "$ROOT/dev/pts"
    mount -t tmpfs -o mode=755 tmpfs "$ROOT/run"
    mkdir -p "$ROOT/run/tilanux-image"
    # No service starts while the payload is built.
    printf '#!/bin/sh\nexit 101\n' > "$ROOT/usr/sbin/policy-rc.d"
    chmod 755 "$ROOT/usr/sbin/policy-rc.d"
    cp /etc/resolv.conf "$ROOT/etc/resolv.conf"

    # The installed system's files of this directory, its Debian sources,
    # and the build's own source of the Tilanux archive.
    cp -r --preserve=mode system/includes/. "$ROOT/"
    rm -f "$ROOT/etc/apt/sources.list"
    cat > "$ROOT/etc/apt/sources.list.d/debian.sources" << EOF
Types: deb
URIs: $DEBIAN_MIRROR
Suites: $DISTRIBUTION $DISTRIBUTION-updates
Components: $AREAS
Signed-By: $DEBIAN_KEYRING

Types: deb
URIs: $DEBIAN_SECURITY_MIRROR
Suites: $DISTRIBUTION-security
Components: $AREAS
Signed-By: $DEBIAN_KEYRING
EOF
    install -m 644 "$COMMITTED_KEYRING" "$ROOT/run/tilanux-image/$ARCHIVE_KEYRING"
    printf 'deb [signed-by=/run/tilanux-image/%s] %s %s main\n' \
        "$ARCHIVE_KEYRING" "$(archive_url)" "$(archive_suite)" \
        > "$ROOT/etc/apt/sources.list.d/tilanux-build.list"

    local selection packages
    selection="$(list_packages system/packages.list \
        config/package-lists/firmware.list.chroot config/package-lists/hardware.list.chroot)"
    mapfile -t packages <<<"$selection"
    in_payload apt-get update
    in_payload apt-get install --yes --no-install-recommends "${packages[@]}"

    run_payload_hook config/hooks/normal/0100-tilanux-dm.hook.chroot
    run_payload_hook config/hooks/normal/0150-offered-locales.hook.chroot
    local hook
    for hook in system/hooks/*.hook.chroot; do
        run_payload_hook "$hook"
    done

    build_offline_pool

    # The build's state, none of it the installed system's: its archive
    # source and keyring, APT's lists and caches, the service policy, the
    # build host's name server, the machine identity the installer creates
    # anew, logs and temporary files.
    rm -f "$ROOT/etc/apt/sources.list.d/tilanux-build.list"
    in_payload apt-get clean
    rm -rf "$ROOT"/var/lib/apt/lists/* "$ROOT"/var/cache/apt/*.bin
    rm -f "$ROOT/usr/sbin/policy-rc.d" "$ROOT/etc/resolv.conf"
    rm -f "$ROOT/etc/machine-id" "$ROOT/var/lib/dbus/machine-id" "$ROOT/var/lib/systemd/random-seed"
    rm -f "$ROOT"/var/lib/dpkg/*-old "$ROOT"/var/cache/debconf/*-old
    rm -rf "$ROOT"/var/log/apt/* "$ROOT"/tmp/* "$ROOT"/var/tmp/* "$ROOT/root/.cache"
    rm -f "$ROOT"/var/log/dpkg.log "$ROOT"/var/log/alternatives.log "$ROOT"/var/log/bootstrap.log

    # A clean package database: every package fully installed, none broken
    # or half-configured, none removed with its configuration left.
    local audit unclean
    audit="$(in_payload dpkg --audit)"
    unclean="$(in_payload dpkg-query -W -f='${db:Status-Abbrev} ${Package}\n' | awk '$1 != "ii"')"
    if [[ -n "$audit" || -n "$unclean" ]]; then
        echo "The system payload's package database is not clean:" >&2
        printf '%s\n' "$audit" "$unclean" >&2
        exit 1
    fi
    if [[ -e "$ROOT/usr/lib/live" ]]; then
        echo "The system payload contains /usr/lib/live." >&2
        exit 1
    fi

    # The payload's kernel, which the manifest names.
    local kernels
    kernels="$(in_payload dpkg-query -W -f='${db:Status-Abbrev} ${Package} ${Version}\n' 'linux-image-[0-9]*' \
        | awk '$1 == "ii" { print $2, $3 }')"
    if [[ "$(wc -l <<<"$kernels")" -ne 1 || -z "$kernels" ]]; then
        echo "The system payload must install exactly one kernel package, not:" >&2
        printf '%s\n' "$kernels" >&2
        exit 1
    fi
    KERNEL_PACKAGE="${kernels%% *}"
    KERNEL_VERSION="${kernels#* }"

    unmount_payload
    echo "Compressing the system payload."
    mksquashfs "$ROOT" "$MEDIUM_SYSTEM/filesystem.squashfs" -noappend -comp xz -no-progress
    rm -rf "$ROOT"
    write_payload_manifest
}

# The boot loader packages and their dependencies that the payload lacks,
# downloaded by the payload's own APT from the same archives, as a Debian
# repository of the payload's release (TargetPackages.cpp reads it as
# "deb [trusted=yes] file:<pool> <codename> main").
build_offline_pool() {
    local pool="$MEDIUM_SYSTEM/offline-pool"
    local cache=/run/tilanux-image/offline-pool
    local codename package packages
    packages="$(list_packages system/offline-pool.list)"
    [[ -n "$packages" ]] || {
        echo "system/offline-pool.list names no package for $ARCH." >&2
        exit 1
    }
    codename="$(. "$ROOT/etc/os-release" && echo "${VERSION_CODENAME:-}")"
    [[ -n "$codename" ]] || {
        echo "The system payload's os-release names no release codename." >&2
        exit 1
    }
    mkdir -p "$ROOT$cache/partial" "$pool/pool/main" "$pool/dists/$codename/main/binary-$ARCH"
    while read -r package; do
        if in_payload dpkg-query -W -f='${db:Status-Abbrev}' "$package" 2>/dev/null | grep -q '^ii'; then
            echo "The offline pool's $package is installed in the system payload." >&2
            exit 1
        fi
        in_payload apt-get install --yes --no-install-recommends --download-only \
            -o Dir::Cache::archives="$cache" "$package"
        if ! compgen -G "$ROOT$cache/${package}_*.deb" >/dev/null; then
            echo "The offline pool lacks $package." >&2
            exit 1
        fi
    done <<<"$packages"
    mv "$ROOT$cache"/*.deb "$pool/pool/main/"
    rm -rf "${ROOT:?}$cache"
    (
        cd "$pool"
        apt-ftparchive packages pool > "dists/$codename/main/binary-$ARCH/Packages"
        gzip -9nk "dists/$codename/main/binary-$ARCH/Packages"
        apt-ftparchive \
            -o APT::FTPArchive::Release::Origin=Tilanux \
            -o APT::FTPArchive::Release::Label="Tilanux offline pool" \
            -o APT::FTPArchive::Release::Suite="$codename" \
            -o APT::FTPArchive::Release::Codename="$codename" \
            -o APT::FTPArchive::Release::Architectures="$ARCH" \
            -o APT::FTPArchive::Release::Components=main \
            release "dists/$codename" > Release.new
        mv Release.new "dists/$codename/Release"
    )
    echo "Offline pool:"
    ls -1 "$pool/pool/main"
}

# system/payload.manifest, exactly as PayloadVerification.h defines it.
write_payload_manifest() {
    local payload="$MEDIUM_SYSTEM/filesystem.squashfs"
    local sha256 bytes
    sha256="$(sha256sum "$payload" | cut -d' ' -f1)"
    bytes="$(stat -c%s "$payload")"
    [[ "$sha256" =~ ^[0-9a-f]{64}$ && "$bytes" =~ ^[1-9][0-9]*$ ]] || {
        echo "Cannot measure the system payload $payload." >&2
        exit 1
    }
    [[ "$KERNEL_PACKAGE" =~ ^[a-z0-9][a-z0-9+.-]+$ && "$KERNEL_VERSION" =~ ^[0-9][0-9A-Za-z.+~:-]*$ ]] || {
        echo "The system payload's kernel is not a package name and version: $KERNEL_PACKAGE $KERNEL_VERSION" >&2
        exit 1
    }
    printf 'sha256=%s\nbytes=%s\nkernel_package=%s\nkernel_version=%s\nrevision=%s\n' \
        "$sha256" "$bytes" "$KERNEL_PACKAGE" "$KERNEL_VERSION" "$REVISION" \
        > "$MEDIUM_SYSTEM/payload.manifest"
    echo "System payload manifest:"
    cat "$MEDIUM_SYSTEM/payload.manifest"
}

build_system_payload

# --- The installation environment and the medium -----------------------------

lb clean --purge || true
lb config \
    --mode debian \
    --distribution "$DISTRIBUTION" \
    --architecture "$ARCH" \
    --binary-image "$IMAGE" \
    "${OPTIONS[@]}" \
    --archive-areas "$AREAS" \
    --mirror-bootstrap "$DEBIAN_MIRROR" \
    --mirror-chroot "$DEBIAN_MIRROR" \
    --mirror-chroot-security "$DEBIAN_SECURITY_MIRROR" \
    --mirror-binary "$DEBIAN_MIRROR" \
    --mirror-binary-security "$DEBIAN_SECURITY_MIRROR" \
    --apt-recommends false \
    --firmware-chroot false \
    --debootstrap-options "--include=ca-certificates" \
    --bootappend-live "boot=live quiet loglevel=3 splash plymouth.force-scale=1 vt.global_cursor_default=0 nouveau.atomic=1" \
    --iso-application "Tilanux${VERSION:+ $VERSION}" \
    --iso-publisher "Tilanux; https://tilanux.github.io/" \
    --iso-volume "Tilanux${VERSION:+ $VERSION} $ARCH"
lb build
if [[ ! -f "$ISO" ]]; then
    echo "Expected ISO was not produced: $ISO" >&2
    exit 1
fi
mv "$ISO" "$NAME.iso"
cp "$MEDIUM_SYSTEM/payload.manifest" "$NAME.payload.manifest"
echo "==> $NAME.iso"
