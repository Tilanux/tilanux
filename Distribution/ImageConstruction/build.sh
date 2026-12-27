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
#    machine identity, logs) is not left in it. check-system-payload.py fails
#    the build unless the finished root is clean by those rules.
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
# One kernel: the environment installs the Debian kernel package and version
# the system payload resolved, and the medium boots that package's binary.
# The build fails unless the payload owns exactly one kernel through
# linux-image-<arch>, unless both images carry that package and version, one
# module directory of its release and the same kernel binary byte for byte,
# and unless every kernel the medium boots is that binary. It also fails when
# a package of either selection cannot be resolved, and when a boot loader
# package of the offline pool cannot be installed into the payload from the
# pool alone.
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
for tool in debootstrap mksquashfs apt-ftparchive lb findmnt python3; do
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
# A copy of the system payload's kernel binary, kept off the medium, which
# the installation environment's and the medium's kernels must equal.
PAYLOAD_KERNEL="$PAYLOAD_WORK/kernel/vmlinuz"
# The chroot-only APT preference that pins the installation environment's
# kernel to the system payload's (live-build removes it from the image).
KERNEL_PIN="config/archives/tilanux-kernel.pref.chroot"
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
# The fully installed packages of a dpkg status file, "name version" per line.
installed_packages() {
    awk 'BEGIN { RS = ""; FS = "\n" }
        {
            name = version = status = ""
            for (i = 1; i <= NF; i++) {
                if ($i ~ /^Package: /) name = substr($i, 10)
                else if ($i ~ /^Version: /) version = substr($i, 10)
                else if ($i ~ /^Status: /) status = substr($i, 9)
            }
            if (status == "install ok installed") print name, version
        }' "$1"
}
# The installed Debian kernel image packages among installed_packages output.
kernel_packages() {
    awk '$1 ~ /^linux-image-[0-9]/' <<<"$1"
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

# The system payload's kernel, the one kernel of both images: exactly one
# installed Debian kernel image package, owned through the
# linux-image-<arch> metapackage that APT upgrades it with, whose kernel
# release names the package, the payload's only /boot/vmlinuz-<release> and
# its only module directory. Sets KERNEL_PACKAGE and KERNEL_VERSION, which the
# manifest records and the installation environment is pinned to, and
# KERNEL_RELEASE, and keeps the binary as PAYLOAD_KERNEL.
resolve_payload_kernel() {
    local installed kernels release images modules meta depends
    installed="$(installed_packages "$ROOT/var/lib/dpkg/status")"
    kernels="$(kernel_packages "$installed")"
    if [[ -z "$kernels" || "$(wc -l <<<"$kernels")" -ne 1 ]]; then
        echo "The system payload must install exactly one kernel package, not:" >&2
        printf '%s\n' "$kernels" >&2
        exit 1
    fi
    KERNEL_PACKAGE="${kernels%% *}"
    KERNEL_VERSION="${kernels#* }"
    release="${KERNEL_PACKAGE#linux-image-}"
    # live-build installs linux-image-<release> as <packages>-<flavour>, with
    # the architecture's flavour (amd64, arm64).
    if [[ "$release" != *-"$ARCH" ]]; then
        echo "The kernel package $KERNEL_PACKAGE is not of the $ARCH flavour." >&2
        exit 1
    fi
    images="$(in_payload dpkg-query -L "$KERNEL_PACKAGE" | awk '/^\/boot\/vmlinuz-[^\/]+$/')"
    if [[ "$images" != "/boot/vmlinuz-$release" ]]; then
        echo "The kernel package $KERNEL_PACKAGE does not install exactly /boot/vmlinuz-$release:" >&2
        printf '%s\n' "$images" >&2
        exit 1
    fi
    images="$(find "$ROOT/boot" -mindepth 1 -maxdepth 1 -name 'vmlinuz-*' -printf '%f\n')"
    modules="$(find "$ROOT/usr/lib/modules" -mindepth 1 -maxdepth 1 -printf '%f\n')"
    if [[ "$images" != "vmlinuz-$release" || "$modules" != "$release" ]]; then
        echo "The system payload must carry only the kernel $release, not the images and module directories:" >&2
        printf '%s\n' "$images" "$modules" >&2
        exit 1
    fi
    meta="linux-image-$ARCH"
    if ! awk -v meta="$meta" '$1 == meta { found = 1 } END { exit !found }' <<<"$installed"; then
        echo "The system payload does not install $meta, through which APT upgrades its kernel." >&2
        exit 1
    fi
    depends="$(in_payload dpkg-query -W -f='${Depends}' "$meta")"
    if ! awk -v RS=', *' -v kernel="$KERNEL_PACKAGE" '$1 == kernel { found = 1 } END { exit !found }' <<<"$depends"; then
        echo "The system payload's $meta does not own its kernel $KERNEL_PACKAGE (Depends: $depends)." >&2
        exit 1
    fi
    KERNEL_RELEASE="$release"
    install -D -m 644 "$ROOT/boot/vmlinuz-$KERNEL_RELEASE" "$PAYLOAD_KERNEL"
    echo "System payload kernel: $KERNEL_PACKAGE $KERNEL_VERSION (release $KERNEL_RELEASE)."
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
    # The lists, not the directories: apt ships var/lib/apt/lists/partial.
    find "$ROOT/var/lib/apt/lists" -mindepth 1 ! -type d -delete
    rm -f "$ROOT"/var/cache/apt/*.bin
    rm -f "$ROOT/usr/sbin/policy-rc.d" "$ROOT/etc/resolv.conf"
    rm -f "$ROOT/etc/machine-id" "$ROOT/var/lib/dbus/machine-id" "$ROOT/var/lib/systemd/random-seed"
    rm -f "$ROOT"/var/lib/dpkg/*-old "$ROOT"/var/cache/debconf/*-old
    rm -rf "$ROOT"/var/log/apt/* "$ROOT"/tmp/* "$ROOT"/var/tmp/* "$ROOT/root/.cache"
    rm -f "$ROOT"/var/log/dpkg.log "$ROOT"/var/log/alternatives.log "$ROOT"/var/log/bootstrap.log

    # Clean by construction, checked before the payload is compressed: no
    # installer or live package, user, rule, session or file; a package
    # database that lists exactly the installed packages, with every listed
    # file installed; no APT lists, build-time archive or machine identity;
    # tilanux-system's essential and optional relations; and the file
    # presentation's ownership. The ISO workflow checks the medium's payload
    # again with the same rules.
    python3 check-system-payload.py "$ROOT" --build-archive "$(archive_url)" --verify-files

    resolve_payload_kernel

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
    verify_offline_pool "$pool" "$codename" "$packages"
}

# Fails unless each boot loader package of the pool installs into the system
# payload with the pool as APT's only source, the way the installer installs
# it (TargetPackages.cpp, installFromOfflinePool): apt resolves the install
# from the pool alone, without a network.
verify_offline_pool() {
    local pool="$1" codename="$2" packages="$3" package
    local work=/run/tilanux-image/offline-pool-check
    mkdir -p "$ROOT$work/pool" "$ROOT$work/lists/partial"
    printf 'deb [trusted=yes] file:%s/pool %s main\n' "$work" "$codename" > "$ROOT$work/sources.list"
    mount --bind -o ro "$pool" "$ROOT$work/pool"
    local only_pool=(-o "Dir::Etc::SourceList=$work/sources.list" -o Dir::Etc::SourceParts=-
        -o "Dir::State::Lists=$work/lists" -o Dir::Cache::pkgcache= -o Dir::Cache::srcpkgcache=)
    in_payload apt-get "${only_pool[@]}" update
    while read -r package; do
        echo "Checking that $package installs from the offline pool alone."
        if ! in_payload apt-get "${only_pool[@]}" --simulate --no-install-recommends install "$package"; then
            echo "The offline pool cannot install $package into the system payload." >&2
            exit 1
        fi
    done <<<"$packages"
    umount "$ROOT$work/pool"
    rm -rf "${ROOT:?}$work"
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

# The environment's kernel is the system payload's kernel package, pinned to
# its version: live-build installs <linux-packages>-<flavour>, which is
# KERNEL_PACKAGE, and the chroot-only preference makes KERNEL_VERSION the
# only version APT installs.
pin_environment_kernel() {
    cat > "$KERNEL_PIN" << EOF
Package: $KERNEL_PACKAGE
Pin: version $KERNEL_VERSION
Pin-Priority: 1001
EOF
}

# Fails unless the installation environment the medium carries installs its
# whole package selection and exactly the system payload's kernel package
# and version, has the payload's kernel release as its only module directory
# and kernel image, and unless every kernel binary the medium boots is that
# image, byte for byte the system payload's.
verify_environment() {
    local image=binary/live/filesystem.squashfs
    local work="$PAYLOAD_WORK/environment"
    [[ -f "$image" ]] || {
        echo "live-build produced no installation environment image: $image" >&2
        exit 1
    }
    rm -rf "$work"
    unsquashfs -no-progress -d "$work" "$image" var/lib/dpkg/status boot >/dev/null

    local installed package missing=()
    installed="$(installed_packages "$work/var/lib/dpkg/status")"
    while read -r package; do
        awk -v package="$package" '$1 == package { found = 1 } END { exit !found }' <<<"$installed" \
            || missing+=("$package")
    done < <(list_packages config/package-lists/*.list.chroot)
    if [[ ${#missing[@]} -ne 0 ]]; then
        echo "The installation environment lacks packages of its selection: ${missing[*]}" >&2
        exit 1
    fi

    local kernels images modules
    kernels="$(kernel_packages "$installed")"
    if [[ "$kernels" != "$KERNEL_PACKAGE $KERNEL_VERSION" ]]; then
        echo "The installation environment's kernel packages are not the system payload's $KERNEL_PACKAGE $KERNEL_VERSION:" >&2
        printf '%s\n' "$kernels" >&2
        exit 1
    fi
    images="$(find "$work/boot" -mindepth 1 -maxdepth 1 -name 'vmlinuz-*' -printf '%f\n')"
    modules="$(unsquashfs -l "$image" usr/lib/modules \
        | awk -F/ '$1 == "squashfs-root" && $2 == "usr" && $3 == "lib" && $4 == "modules" && NF == 5 { print $5 }')"
    if [[ "$images" != "vmlinuz-$KERNEL_RELEASE" || "$modules" != "$KERNEL_RELEASE" ]]; then
        echo "The installation environment must carry only the kernel $KERNEL_RELEASE, not the images and module directories:" >&2
        printf '%s\n' "$images" "$modules" >&2
        exit 1
    fi
    if ! cmp "$work/boot/vmlinuz-$KERNEL_RELEASE" "$PAYLOAD_KERNEL"; then
        echo "The installation environment's kernel binary differs from the system payload's." >&2
        exit 1
    fi

    local booted=() kernel
    mapfile -t booted < <(find binary/live -maxdepth 1 -name 'vmlinuz*' | sort)
    if [[ ! -f "binary/live/vmlinuz-$KERNEL_RELEASE" || ! -f "binary/live/initrd.img-$KERNEL_RELEASE" ]]; then
        echo "The medium does not boot the kernel $KERNEL_RELEASE with its initramfs from /live." >&2
        exit 1
    fi
    for kernel in "${booted[@]}"; do
        if ! cmp "$kernel" "$PAYLOAD_KERNEL"; then
            echo "The medium's kernel $kernel differs from the system payload's." >&2
            exit 1
        fi
    done
    rm -rf "$work"
    echo "One kernel: $KERNEL_PACKAGE $KERNEL_VERSION in both images; the medium boots ${booted[*]}, identical to the system payload's /boot/vmlinuz-$KERNEL_RELEASE."
}

build_system_payload

# --- The installation environment and the medium -----------------------------

# Removes the previous build's chroot, binary tree and stages, so that
# nothing of an earlier environment, or its kernel, is reused.
lb clean --purge
pin_environment_kernel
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
    --linux-flavours "$ARCH" \
    --linux-packages "linux-image-${KERNEL_RELEASE%-"$ARCH"}" \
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
verify_environment
mv "$ISO" "$NAME.iso"
cp "$MEDIUM_SYSTEM/payload.manifest" "$NAME.payload.manifest"
echo "==> $NAME.iso"
