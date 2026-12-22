#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Run inside the isolated composer after signing the installation manifest.
set -euo pipefail
test -f /.dockerenv
export LC_ALL=C
python3 /src/Releases/release.py verify /out/installation.gpg
read -r token abi bytes digest </out/recovery.binding
[[ $token =~ ^[a-z0-9.-]+$ && $abi == "$(cat /out/abi)" ]]
test "$bytes" = "$(stat -c%s /out/recovery.squashfs)"
echo "$digest  /out/recovery.squashfs" | sha256sum -c -
mkdir /work/media
cd /work/media
# ISO9660 identifies the read-only source by its UTC creation timestamp.
stamp=$(date -u -d "@$SOURCE_DATE_EPOCH" +%Y%m%d%H%M%S00)
uuid=$(sed -E 's/(....)(..)(..)(..)(..)(..)(..)/\1-\2-\3-\4-\5-\6-\7/' <<<"$stamp")
mib=$((96 + ($(stat -c%s /out/stock.kernel) + $(stat -c%s /out/recovery.initramfs)) / 1048576))
mkfs.fat --invariant -C -F32 -s 1 efi.img "$((mib*1024))"
printf 'default tilanux-recovery.conf\nauto-entries no\neditor no\n' >loader.conf
cat >tilanux-recovery.conf <<BLS
title Tilanux Recovery
linux /recovery/linux
initrd /recovery/initrd
options boot=tilanux ro noresume panic=15 systemd.gpt_auto=0 quiet splash vt.global_cursor_default=0 systemd.show_status=auto tilanux.release=$token tilanux.kind=external tilanux.uuid=$uuid
BLS
mmd -i efi.img ::EFI ::EFI/BOOT ::loader ::loader/entries ::recovery
put() {
    mcopy -i efi.img "$1" "::$2"
    mcopy -i efi.img "::$2" copy
    cmp "$1" copy
    unlink copy
}
put /out/shim.efi EFI/BOOT/BOOTX64.EFI
put /out/mokmanager.efi EFI/BOOT/mmx64.efi
# Debian shim's compiled second-stage name. The file is signed systemd-boot.
put /out/external.efi EFI/BOOT/grubx64.efi
put /out/stock.kernel recovery/linux
put /out/recovery.initramfs recovery/initrd
put loader.conf loader/loader.conf
put tilanux-recovery.conf loader/entries/tilanux-recovery.conf
fsck.fat -vn efi.img >/media/efi.fsck
files=(release.json release.sig system.tar.zst recovery.deb coordinator.deb installed.packages
       sources.tsv packages.tsv components.tsv indexes versions construction.InRelease construction.gpg
       closure.InRelease closure.gpg)
tree=(/efi.img=efi.img "/images/$token/recovery.squashfs=/out/recovery.squashfs")
for file in "${files[@]}"; do tree+=("/installation/$file=/out/$file"); done
iso='/media/Tilanux Recovery.iso'
xorriso -as mkisofs -R -iso-level 3 -V TILANUX --modification-date="$stamp" \
    -e efi.img -no-emul-boot -efi-boot-part --efi-boot-image \
    -o "$iso" -graft-points "${tree[@]}"
test "$(blkid -p -s UUID -o value "$iso")" = "$uuid"
xorriso -indev "$iso" -report_el_torito plain -report_system_area plain >/media/layout
grep -E 'El Torito boot img .*UEFI' /media/layout
grep -F GPT /media/layout
# Compare the bytes read through ISO9660 with each authenticated input.
for item in "${tree[@]}"; do
    xorriso -osirrox on -indev "$iso" -extract "${item%=*}" readback
    cmp "${item#*=}" readback
    unlink readback
done
cd /media
stat -c '%s %n' 'Tilanux Recovery.iso' | tee size
cp /out/release.json /out/release.sig .
sha256sum 'Tilanux Recovery.iso' release.json release.sig size layout efi.fsck >SHA256SUMS
gpg --batch --detach-sign SHA256SUMS
gpgv --keyring /out/installation.gpg SHA256SUMS.sig SHA256SUMS
sha256sum -c SHA256SUMS
cat SHA256SUMS
