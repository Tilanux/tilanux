#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
cd /work
token=$(cat /recovery/usr/lib/tilanux/recovery-version)
[[ $token =~ ^[a-z0-9.-]+$ ]]
name=tilanux-recovery-image-$token
path=/var/lib/tilanux-recovery/packages/$token
mkdir -p image/DEBIAN "image$path" "image/usr/share/doc/$name"
{
    echo "Runtime package notices are retained under /usr/share/doc inside recovery.squashfs."
    cat /recovery/usr/share/doc/tilanux-recovery-shell/copyright
    cat "/recovery/usr/share/doc/linux-image-$(cat abi)/copyright"
} >"image/usr/share/doc/$name/copyright"
cp /out/{recovery.squashfs,recovery.binding,recovery.initramfs,stock.kernel} "image$path/"
size=$(du -sk image/var | cut -f1)
cat >image/DEBIAN/control <<CONTROL
Package: $name
Version: $SEQUENCE
Section: admin
Priority: optional
Architecture: amd64
Maintainer: Asaad Khan <developer.asaad@gmail.com>
Installed-Size: $size
Description: Independent Tilanux Recovery runtime and matched boot files
 Versioned image for the dedicated Recovery management mount.
CONTROL
# The installer holds both mounts in its private namespace for the full
# dpkg transaction. Refuse unpack outside that lease, including direct dpkg.
cat >image/DEBIAN/preinst <<'GUARD'
#!/bin/sh
set -eu
lease=/run/tilanux-deploy
test -f "$lease"
test "$(stat -c %u:%a "$lease")" = 0:600
test "$(stat -c %d /var/lib/tilanux-recovery)" != "$(stat -c %d /)"
test "$(stat -c %d /boot/efi)" != "$(stat -c %d /)"
test "$(stat -c %d /var/lib/tilanux-recovery /boot/efi)" = "$(cat "$lease")"
GUARD
cat >image/DEBIAN/prerm <<'GUARD'
#!/bin/sh
set -eu
case "$1" in
    upgrade) exec /bin/sh "/var/lib/dpkg/info/$DPKG_MAINTSCRIPT_PACKAGE.preinst" ;;
    *) echo "Recovery is retained. A verified replacement is required." >&2; exit 1 ;;
esac
GUARD
chmod 755 image/DEBIAN/{preinst,prerm}
dpkg-deb -Znone --root-owner-group --build image /out/recovery.deb
test "$(dpkg-deb -f /out/recovery.deb Package)" = "$name"
dpkg-deb -c /out/recovery.deb >/out/recovery.files
