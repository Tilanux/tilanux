#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Authenticate the standalone medium before creating disposable observer copies.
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
cmp "$kernel" /inputs/stock.kernel
(
    cd /inputs/media
    gpgv --keyring /inputs/installation.gpg SHA256SUMS.sig SHA256SUMS
    sha256sum -c SHA256SUMS
    stat -c '%s %n' 'Tilanux Recovery.iso' | diff -u size -
    cmp release.json /inputs/release.json
    cmp release.sig /inputs/release.sig
    cp SHA256SUMS SHA256SUMS.sig size layout efi.fsck /evidence/recovery/
)
ln -s '/inputs/media/Tilanux Recovery.iso' product.iso
xorriso -osirrox on -indev product.iso -extract /efi.img external.fat
# All observations requiring an extra initrd run on a separate disk.
# Locate the GPT ESP and prove it is also the exact El Torito image.
sector=$(sfdisk --json product.iso | jq -er '.partitiontable | select(.sectorsize == 512) |
    [.partitions[] | select(.type == "C12A7328-F81F-11D2-BA4B-00A0C93EC93B")] | select(length == 1) | .[0].start')
efi_bytes=$(stat -c%s external.fat)
cmp -n "$efi_bytes" product.iso external.fat "$((sector*512))" 0
entry=::loader/entries/tilanux-recovery.conf
mcopy -i external.fat "$entry" original.conf
test "$(grep -c '^initrd ' original.conf)" = 1
grep -Fx 'initrd /recovery/initrd' original.conf
grep -F "tilanux.release=$token tilanux.kind=external tilanux.uuid=$(blkid -p -s UUID -o value product.iso)" original.conf
cp original.conf /evidence/recovery/
sed '/^initrd /a initrd /recovery/observer' original.conf >observed.conf
if [[ $MODE == recovery ]]; then
    sed -i 's/quiet splash vt.global_cursor_default=0 systemd.show_status=auto/console=tty0 console=ttyS0,115200/' observed.conf
fi
mcopy -i external.fat observer ::recovery/observer
mcopy -o -i external.fat observed.conf "$entry"
fsck.fat -vn external.fat >/evidence/recovery/observed.fsck
cp --reflink=auto product.iso observed.iso
dd if=external.fat of=observed.iso bs=1M oflag=seek_bytes seek="$((sector*512))" conv=notrunc status=none
# The HTTPS server uses the same authenticated artifacts as offline media.
mkdir installation
cp /inputs/{release.json,release.sig,system.tar.zst,recovery.deb,coordinator.deb,installed.packages,sources.tsv,packages.tsv,components.tsv,indexes,versions,construction.InRelease,construction.gpg,closure.InRelease,closure.gpg} installation/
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
mkdir -p "medium/images/$token"
cp /inputs/recovery.squashfs "medium/images/$token/"
uuid=$(cat /proc/sys/kernel/random/uuid)
part=$(cat /proc/sys/kernel/random/uuid)
efi_mib=$((efi_bytes/1048576))
cp external.fat internal.fat
mcopy -o -i internal.fat /inputs/installed.efi ::EFI/BOOT/grubx64.efi
sed "s/tilanux.kind=external .*/tilanux.kind=internal tilanux.uuid=$uuid tilanux.part=$part/" observed.conf >internal.conf
mcopy -o -i internal.fat internal.conf "$entry"
fsck.fat -vn internal.fat >/evidence/recovery/internal.fsck
start=$((efi_mib+1))
size=$((bytes/1048576+512))
truncate -s "$((start+size+1))M" internal.raw
printf 'label: gpt\nstart=1MiB,size=%sMiB,type=U\nstart=%sMiB,size=%sMiB,type=L,uuid=%s\n' \
  "$efi_mib" "$start" "$size" "$part" | sfdisk internal.raw
sfdisk --dump internal.raw > /evidence/recovery/internal.gpt
dd if=internal.fat of=internal.raw bs=1M seek=1 conv=notrunc,sparse status=none
mkfs.ext4 -qF -d medium -U "$uuid" -b 4096 -E "offset=$((start*1048576))" internal.raw "$((size*256))"
sha256sum product.iso observed.iso internal.raw > /evidence/recovery/media.sha256
run_guest() {
    local kind=$1 width=$2 height=$3
    shift 3
    cp /usr/share/OVMF/OVMF_VARS_4M.fd vars.fd
    timeout 600 python3 /ci/recovery.py "$kind" "${guest[@]}" -device "virtio-vga,xres=$width,yres=$height" "$@"
}
result=0
run_guest standalone 1024 768 -nic none -device qemu-xhci -drive if=none,id=stick,file=product.iso,readonly=on,format=raw \
    -device usb-storage,drive=stick,bootindex=1 || result=1
run_guest optical 800 600 -nic none -drive file=observed.iso,media=cdrom,readonly=on,format=raw || result=1
run_guest usb 1024 768 -nic none -device qemu-xhci -drive if=none,id=stick,file=observed.iso,readonly=on,format=raw \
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
