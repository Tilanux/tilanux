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
# Embed the same canonical identity in the authenticated maintainer scripts
# and the dpkg payload. The unpacked manifest alone cannot authorize its files.
PYTHONPATH=/src/Releases python3 - "$token" "$name" "$SEQUENCE" >"image$path/image-manifest.json" <<'PYTHON'
from release import artifact, encode, Path, sys
token, package, version = sys.argv[1:]
out = Path("/out")
abi = Path("abi").read_text().strip()
manifest = dict(schema=1, release=token, package=package, version=version, abi=abi,
                runtime=artifact(out / "recovery.squashfs"), kernel=artifact(out / "stock.kernel"),
                initramfs=artifact(out / "recovery.initramfs"))
sys.stdout.buffer.write(encode(manifest))
PYTHON
manifest=$(cat "image$path/image-manifest.json")
[[ $manifest != *"'"* ]]
chmod 0644 "image$path"/*
size=$(du -sk image/var | cut -f1)
cat >image/DEBIAN/control <<CONTROL
Package: $name
Version: $SEQUENCE
Section: admin
Priority: optional
Architecture: amd64
Maintainer: Asaad Khan <developer.asaad@gmail.com>
Installed-Size: $size
Pre-Depends: tilanux-recovery-deploy (= 1)
Description: Independent Tilanux Recovery runtime and matched boot files
 Versioned image for the dedicated Recovery management mount.
CONTROL
mkdir -p coordinator/DEBIAN coordinator/usr/share/doc/tilanux-recovery
cp /recovery/usr/share/doc/tilanux-recovery-shell/copyright coordinator/usr/share/doc/tilanux-recovery/
cat >coordinator/DEBIAN/control <<CONTROL
Package: tilanux-recovery
Version: $SEQUENCE
Section: admin
Priority: optional
Architecture: amd64
Maintainer: Asaad Khan <developer.asaad@gmail.com>
Depends: $name (= $SEQUENCE), tilanux-recovery-deploy (= 1)
Description: Tilanux Recovery image selection
 Selects the independent runtime for the dedicated Recovery volume.
CONTROL
# Do not run successful configuration or removal operations during dpkg's
# error unwind. A same-version upgrade still passes through the new preinst.
script() {
    local dest=$1 action=$2 event=$3
    cat >"$dest" <<SCRIPT
#!/bin/sh
# Copyright (c) 2026 Asaad Khan. All rights reserved.
set -eu
case "\$1" in
    $event) exec /usr/libexec/tilanux-boot package $action '$manifest' ;;
    deconfigure) exit 1 ;;
esac
SCRIPT
    chmod 0755 "$dest"
}
script image/DEBIAN/preinst unpack 'install|upgrade'
script image/DEBIAN/postinst prepare configure
script image/DEBIAN/prerm remove remove
script image/DEBIAN/postrm removed remove
script coordinator/DEBIAN/postinst activate configure
cat >coordinator/DEBIAN/prerm <<'GUARD'
#!/bin/sh
# Copyright (c) 2026 Asaad Khan. All rights reserved.
set -eu
case "$1" in
    upgrade|failed-upgrade) exit 0 ;;
    *) echo "Keep the Recovery coordinator installed to maintain independent startup." >&2; exit 1 ;;
esac
GUARD
chmod 0755 coordinator/DEBIAN/prerm
dpkg-deb -Znone --root-owner-group --build image /out/recovery.deb
dpkg-deb --root-owner-group --build coordinator /out/coordinator.deb
test "$(dpkg-deb -f /out/recovery.deb Package)" = "$name"
test "$(dpkg-deb -f /out/coordinator.deb Depends)" = "$name (= $SEQUENCE), tilanux-recovery-deploy (= 1)"
for script in image/DEBIAN/{preinst,postinst,prerm,postrm} coordinator/DEBIAN/{postinst,prerm}; do
    /bin/sh -n "$script"
done
dpkg-deb -c /out/recovery.deb >/out/recovery.files
