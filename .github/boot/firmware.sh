#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
abi=$(cat /inputs/abi)
mkdir bootstrap
tar --zstd --numeric-owner --acls --xattrs --xattrs-include='*' -xf /inputs/recovery.tar.zst -C bootstrap
cp /ci/{bootstrap,observe,observe.service} bootstrap/
chmod +x bootstrap/bootstrap
cp build/tilanux-media bootstrap/
cp recovery/usr/lib/tilanux/{tilanux-deploy,boot.pem,commit.pub,release.pub} bootstrap/usr/lib/tilanux/
mv A bootstrap/
/usr/lib/systemd/ukify build --linux="bootstrap/boot/vmlinuz-$abi" --initrd=/inputs/recovery.initramfs \
  --cmdline="root=LABEL=G2Fixture rw init=/bootstrap panic=5 console=ttyS0,115200" \
  --os-release=@bootstrap/usr/lib/os-release --uname="$abi" --secureboot-private-key=keys/boot \
  --secureboot-certificate=trust/boot.pem --output=fixture.efi
mkfs.ext4 -qF -E lazy_itable_init=1,lazy_journal_init=1 -L G2Fixture -d bootstrap fixture.ext4 16G
mkfs.ext4 -qF -E lazy_itable_init=1,lazy_journal_init=1 -L G2Update -d B update.ext4 10G
truncate -s 512M fixture.raw
mkfs.fat -F32 fixture.raw
mmd -i fixture.raw ::EFI ::EFI/BOOT
mcopy -i fixture.raw fixture.efi ::EFI/BOOT/BOOTX64.EFI
truncate -s 58G target.raw
sfdisk target.raw <<'LAYOUT'
label: gpt
start=1MiB, size=1536MiB, type=U
start=1537MiB, size=30GiB, type=9274d304-d613-471b-a95d-2f3f2573cc85
start=32257MiB, size=25GiB, type=e7d586d4-e82c-4e29-a8d7-a5262d3f19b0
LAYOUT
sfdisk --json target.raw >/evidence/layout.json
mkfs.fat -F32 -s 8 -h 2048 -C esp.fat 1572864
fsck.fat -vn esp.fat
dd if=esp.fat of=target.raw bs=1M seek=1 conv=sparse,notrunc status=none
mkfs.ext4 -qF -O verity -E offset=$((1537*1048576)) target.raw 30G
mkfs.ext4 -qF -O verity -E offset=$((32257*1048576)) target.raw 25G
for kind in network offline; do
  size=7
  if [[ $kind == offline ]]; then size=12; fi
  image=$kind.raw
  truncate -s "$((size + 1))G" "$image"
  sfdisk "$image" <<LAYOUT
label: gpt
start=1MiB, size=512MiB, type=U
start=513MiB, size=${size}GiB, type=e7d586d4-e82c-4e29-a8d7-a5262d3f19b0
LAYOUT
  sfdisk --json "$image" >"/evidence/$kind.json"
  mkfs.fat -F32 -s 8 -h 2048 -C "$kind.fat" 524288
  dd if="$kind.fat" of="$image" bs=1M seek=1 conv=sparse,notrunc status=none
  mkfs.ext4 -qF -O verity -E offset=$((513*1048576)) "$image" "${size}G"
done
cp secure.fd vars.fd
df -h .
python3 /ci/firmware.py
