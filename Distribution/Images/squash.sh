#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
cd /work
abi=$(cat abi)
token=$(python3 -c 'import json; print(json.load(open("/out/recovery.identity"))["id"])')
[[ $token =~ ^[a-z0-9.-]+$ ]]
echo "$token" >/recovery/usr/lib/tilanux/recovery-version
for option in SQUASHFS SQUASHFS_ZSTD BLK_DEV_LOOP ISO9660_FS; do
    grep -Ex "CONFIG_${option}=[ym]" "/recovery/boot/config-$abi"
done
image=/out/recovery.squashfs
# Keep package notices and attribution while dropping manuals and examples.
find /recovery/usr/share/doc -type f ! -name copyright ! -iname '*license*' ! -iname '*notice*' \
    ! -iname 'CC-*' ! -name '*.xml' -delete
# The kernel and initramfs live outside the read-only filesystem.
find /recovery/boot -mindepth 1 -delete
for link in /recovery/{initrd.img,vmlinuz}{,.old}; do
    if [[ -L $link ]]; then unlink "$link"; fi
done
mksquashfs /recovery "$image" -noappend -no-progress -processors 2 -comp zstd -Xcompression-level 15 \
    -wildcards -e 'dev/*' 'usr/share/man' 'usr/share/info' 'usr/share/lintian'
unsquashfs -s "$image" | tee /out/recovery.compression
grep -Fx 'Compression zstd' /out/recovery.compression
unsquashfs -cat "$image" usr/lib/tilanux/recovery-version | grep -Fx "$token"
unsquashfs -ll "$image" >recovery.paths
if grep -E '/(AGENTS.md|TASKS.md|tasklist.md|prompt.md|system.tar.zst|tilanux-compositor|tilanux-dm|tilanux-installer|signing_key.pem)$' recovery.paths; then
    exit 1
fi
# An additional initramfs member carries the digest of the finished root.
# The runtime contains neither this archive nor any copy of itself.
echo "$token $abi $(stat -c%s "$image") $(sha256sum "$image" | cut -d' ' -f1)" >recovery.identity
touch -d "@$SOURCE_DATE_EPOCH" recovery.identity
initrd=/out/recovery.initramfs
truncate -s %4 "$initrd"
stat -c %s "$initrd" >/out/recovery.initrd-size
echo recovery.identity | cpio -o --reproducible -H newc >>"$initrd"
cp recovery.identity /out/recovery.binding
stat -c '%n %s' "$image" "$initrd"
