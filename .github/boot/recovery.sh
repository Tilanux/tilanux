#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Disposable Type 1 fixtures under §17. No installed System or account disk.
set -euo pipefail
test -f /.dockerenv
test "$PWD" = /work
export LC_ALL=C PYTHONPATH=/src/Releases
mkdir -p /evidence/recovery
python3 /ci/verify-inputs.py
read -r token abi bytes digest </inputs/recovery.binding
test "$abi" = "$(cat /inputs/abi)"
test "$bytes" = "$(stat -c%s /inputs/recovery.squashfs)"
echo "$digest  /inputs/recovery.squashfs" | sha256sum -c -
unsquashfs -s /inputs/recovery.squashfs | tee /evidence/recovery/root
dpkg-deb -x /inputs/kernel.deb stock
kernel="stock/boot/vmlinuz-$abi"
# Instrument only the CI guest. The appended member installs a read-only
# observer and its peer AP under /run. No test hooks in the real initramfs.
mkdir -p observe/conf/conf.d observe/fixture
cat >observe/conf/conf.d/zz-observe <<'CONFIG'
cat >>/scripts/init-premount/ORDER <<'PREMOUNT'
mkdir -p /run/systemd/system/tilanux-recovery.target.wants
cp -r /fixture /run/
if [ -f /fixture/tilanux-installation ]; then
    mkdir -p /run/fixture/component
    mount -t tmpfs -o size=16M,mode=0700,nosuid,nodev,exec tmpfs /run/fixture/component
    cp /fixture/tilanux-installation /run/fixture/component/
    chmod 0755 /run/fixture/component/tilanux-installation
fi
if [ -f /fixture/https.conf ]; then
    mkdir -p /run/systemd/system/tilanux-installation.service.d
    cp /fixture/https.conf /run/systemd/system/tilanux-installation.service.d/
fi
cp /fixture/observe.service /run/systemd/system/
ln -s ../observe.service /run/systemd/system/tilanux-recovery.target.wants/observe.service
PREMOUNT
CONFIG
cp /ci/recovery-check /ci/wireless /radio/usr/sbin/hostapd observe/fixture/
if [[ ${1:-recovery} != recovery ]]; then
    openssl req -x509 -newkey rsa:3072 -nodes -days 1 -keyout server.key -out observe/fixture/ca.pem \
        -subj /CN=10.0.2.2 -addext subjectAltName=IP:10.0.2.2
    cp /ci/install-check observe/fixture/recovery-check
    echo "$MODE" >observe/fixture/suite
    cat >observe/fixture/https.conf <<'HTTPS'
[Service]
BindReadOnlyPaths=/run/fixture/ca.pem:/etc/ssl/certs/ca-certificates.crt
HTTPS
    if [[ ${COMPONENT_ONLY:-false} == true ]]; then
        test -s /evidence/component
        cmake -S /installation -DDISTRIBUTION=/src -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
        cmake --build build --target tilanux-installation -j 3
        cp build/tilanux-installation observe/fixture/
        sha256sum observe/fixture/tilanux-installation >>/evidence/component
        echo 'BindReadOnlyPaths=/run/fixture/component/tilanux-installation:/usr/libexec/tilanux-installation' >>observe/fixture/https.conf
    fi
fi
cat >observe/fixture/observe.service <<'UNIT'
[Unit]
Description=Disposable Recovery observer
After=tilanux-recovery-shell.service NetworkManager.service tilanux-recovery-ready.service
[Service]
ExecStart=/bin/bash /run/fixture/recovery-check
StandardInput=tty
StandardOutput=tty
StandardError=tty
TTYPath=/dev/ttyS0
UNIT
(cd observe && find . -print0 | cpio --null -o -H newc >../observer)
mkdir -p "medium/images/$token"
cp /inputs/recovery.squashfs "medium/images/$token/"
uuid=$(cat /proc/sys/kernel/random/uuid)
part=$(cat /proc/sys/kernel/random/uuid)
efi_mib=$(( 96 + ($(stat -c%s "$kernel") + $(stat -c%s /inputs/recovery.initramfs)) / 1048576 ))
make_esp() {
    local name=$1 options=$2 boot=/inputs/external.efi
    if [[ $name == internal.fat ]]; then boot=/inputs/installed.efi; fi
    mkfs.fat -C -F32 -s 1 "$name" "$((efi_mib*1024))"
    mmd -i "$name" ::EFI ::EFI/BOOT ::loader ::loader/entries ::recovery
    mcopy -i "$name" /inputs/shim.efi ::EFI/BOOT/BOOTX64.EFI
    mcopy -i "$name" /inputs/mokmanager.efi ::EFI/BOOT/mmx64.efi
    # Debian shim uses this second-stage filename for both signed loaders.
    mcopy -i "$name" "$boot" ::EFI/BOOT/grubx64.efi
    mcopy -i "$name" "$kernel" ::recovery/linux
    mcopy -i "$name" /inputs/recovery.initramfs ::recovery/initrd
    mcopy -i "$name" observer ::recovery/observer
    printf 'default tilanux-recovery.conf\nauto-entries no\neditor no\n' >loader.conf
    local console="console=tty0 console=ttyS0,115200"
    if [[ $MODE != recovery ]]; then console="quiet splash vt.global_cursor_default=0 systemd.show_status=auto"; fi
    cat >tilanux-recovery.conf <<BLS
title Tilanux Recovery
linux /recovery/linux
initrd /recovery/initrd
initrd /recovery/observer
options boot=tilanux ro noresume panic=15 systemd.gpt_auto=0 $console tilanux.release=$token $options
BLS
    mcopy -i "$name" loader.conf ::loader/
    mcopy -i "$name" tilanux-recovery.conf ::loader/entries/
    fsck.fat -vn "$name" >"/evidence/recovery/$name.fsck"
}
# Date in UTC, including centiseconds. The ISO filesystem UUID is derived
# from the PVD creation time, independent of the removable device name.
stamp=$(date -u +%Y%m%d%H%M%S00)
iso_id=$(sed -E 's/(....)(..)(..)(..)(..)(..)(..)/\1-\2-\3-\4-\5-\6-\7/' <<<"$stamp")
make_esp external.fat "tilanux.kind=external tilanux.uuid=$iso_id"
mkdir installation
cp /inputs/{release.json,release.sig,system.tar.zst,recovery.deb,coordinator.deb,installed.packages,sources.tsv,packages.tsv,components.tsv,indexes,versions,construction.InRelease,construction.gpg,closure.InRelease,closure.gpg} installation/
xorriso -as mkisofs -R -iso-level 3 -V TILANUX --modification-date="$stamp" \
  -e efi.img -no-emul-boot -efi-boot-part --efi-boot-image \
  -o recovery.iso -graft-points /=medium /efi.img=external.fat /installation=installation
xorriso -indev recovery.iso -report_el_torito plain -report_system_area plain > /evidence/recovery/iso
test "$(blkid -p -s UUID -o value recovery.iso)" = "$iso_id"
cpu=max
if [[ -c /dev/kvm ]]; then cpu=host; fi
guest=(qemu-system-x86_64 -machine 'q35,accel=kvm:tcg,smm=on' -global driver=cfi.pflash01,property=secure,value=on -cpu "$cpu" -m 4096 -smp 3
       -no-reboot -display none -vga none -device virtio-keyboard-pci -device virtio-tablet-pci
       -drive 'if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.secboot.fd'
       -drive 'if=pflash,format=raw,file=vars.fd')
if [[ ${1:-recovery} != recovery ]]; then
    source /ci/installation.sh
    exit 0
fi
make_esp internal.fat "tilanux.kind=internal tilanux.uuid=$uuid tilanux.part=$part"
start=$((efi_mib+1))
size=$((bytes/1048576+512))
truncate -s "$((start+size+1))M" internal.raw
printf 'label: gpt\nstart=1MiB,size=%sMiB,type=U\nstart=%sMiB,size=%sMiB,type=L,uuid=%s\n' \
  "$efi_mib" "$start" "$size" "$part" | sfdisk internal.raw
sfdisk --dump internal.raw > /evidence/recovery/internal.gpt
dd if=internal.fat of=internal.raw bs=1M seek=1 conv=notrunc,sparse status=none
mkfs.ext4 -qF -d medium -U "$uuid" -b 4096 -E "offset=$((start*1048576))" internal.raw "$((size*256))"
sha256sum recovery.iso internal.raw > /evidence/recovery/media.sha256
run_guest() {
    local kind=$1 width=$2 height=$3
    shift 3
    cp /usr/share/OVMF/OVMF_VARS_4M.fd vars.fd
    timeout 600 python3 /ci/recovery.py "$kind" "${guest[@]}" -device "virtio-vga,xres=$width,yres=$height" "$@"
}
result=0
run_guest optical 800 600 -nic none -drive file=recovery.iso,media=cdrom,readonly=on,format=raw || result=1
run_guest usb 1024 768 -nic none -device qemu-xhci -drive if=none,id=stick,file=recovery.iso,readonly=on,format=raw \
    -device usb-storage,drive=stick,bootindex=1 || result=1
run_guest internal 1280 800 -nic user,model=virtio-net-pci -drive if=none,id=local,file=internal.raw,format=raw \
    -device virtio-blk-pci,drive=local,bootindex=1 || result=1
# A cloned disk has the same UUIDs. Refuse it before attaching either copy.
run_guest duplicate 800 600 -nic none \
    -drive if=none,id=local,file=internal.raw,format=raw,readonly=on -device virtio-blk-pci,drive=local,bootindex=1 \
    -drive if=none,id=clone,file=internal.raw,format=raw,readonly=on -device virtio-blk-pci,drive=clone || result=1
sha256sum -c /evidence/recovery/media.sha256
# Corrupt only a disposable copy. Its valid ESP must never lead to a shell.
cp --sparse=always --reflink=auto internal.raw damaged.raw
python3 - <<'PY'
import mmap
with open('damaged.raw','r+b') as disk, open('/inputs/recovery.squashfs','rb') as image:
    with mmap.mmap(disk.fileno(), 0) as view:
        index = view.find(image.read(4096))
        assert index > 0
        view[index + 1024] ^= 1
PY
run_guest damaged 800 600 -nic none -drive if=none,id=local,file=damaged.raw,format=raw \
    -device virtio-blk-pci,drive=local,bootindex=1 || result=1
# Leave the complete ESP while taking the Recovery filesystem away.
dd if=/dev/zero of=damaged.raw bs=1M seek="$start" count=1 conv=notrunc status=none
run_guest absent 800 600 -nic none -drive if=none,id=local,file=damaged.raw,format=raw \
    -device virtio-blk-pci,drive=local,bootindex=1 || result=1
exit "$result"
