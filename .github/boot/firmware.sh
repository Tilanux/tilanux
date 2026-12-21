#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
# Only regular files in the isolated builder. These preformatted disks
# exercise the platform and storage regressions separately from installation.
test -f /.dockerenv
test "$PWD" = /work
test ! -e target.raw
abi=$(cat /inputs/abi)
manager=/inputs/installed.efi
pair=$(( $(stat -c%s "root/boot/vmlinuz-$abi") + $(stat -c%s /inputs/installed.initramfs) ))
rescue=$(( $(stat -c%s "root/boot/vmlinuz-$abi") + $(stat -c%s /inputs/recovery.initramfs) ))
system=$(du -sB1 root | cut -f1)
archive=$(stat -c%s /inputs/system.tar.zst)
base=$(stat -c%s /inputs/recovery.squashfs)
# Reserve two copies of each measured pair and two compressed Recovery images.
echo "$((2*pair)) $((2*rescue)) $(( $(stat -c%s "$manager") + $(stat -c%s /inputs/shim.efi) + $(stat -c%s /inputs/mokmanager.efi) )) $pair $system $base $((archive+base)) $((2*base)) $base" \
  | tee measurements /evidence/measurements root/fixture/measurements
cat >entry <<BLS
title Tilanux storage fixture
linux /fixture/linux
initrd /fixture/initrd
BLS
printf 'default tilanux-fixture.conf\nauto-entries no\neditor no\n' >loader.conf

foreign_hash() {
  dd if=target.raw bs=1M skip=1 count=96 status=none | sha256sum
}
for sector in 512 4096; do
  mkdir "$sector"
  cd "$sector"
  cp ../measurements .
  truncate -s 88G target.raw
  truncate -s 60G spare.raw
  printf 'label: gpt\nstart=1MiB,size=96MiB,type=L\n' | sfdisk spare.raw
  mkfs.ext4 -qF -E offset=1048576 spare.raw 96M
  sfdisk --dump spare.raw >spare.before
  start=1
  if [[ $sector == 512 ]]; then
    start=97
    printf 'label: gpt\nstart=1MiB,size=96MiB,type=U\n' | sfdisk target.raw
    mkfs.fat -F32 -s 1 -C foreign.fat 98304
    mmd -i foreign.fat ::EFI ::EFI/Microsoft
    echo 'Independent foreign files' >sentinel
    mcopy -i foreign.fat sentinel ::EFI/Microsoft/sentinel
    dd if=foreign.fat of=target.raw bs=1M seek=1 conv=notrunc,sparse status=none
    foreign_hash >/evidence/foreign.before
    sfdisk --dump target.raw | grep '^target.raw1 ' >/evidence/entry.before
  fi
  ../storage-check prepare <<<"$sector $((start*1048576))" >parts
  sfdisk --sector-size "$sector" --json target.raw >"/evidence/$sector.json"
  python3 - "$sector" <<'PY' >../root/fixture/association
import json, sys
pt = json.load(open('/evidence/' + sys.argv[1] + '.json'))['partitiontable']
assert pt['sectorsize'] == int(sys.argv[1])
assert len(pt['partitions']) == (5 if sys.argv[1] == '512' else 4)
print(pt['id'].lower())
PY
  mapfile -t parts <parts
  read -r offset bytes guid <<<"${parts[0]}"
  mkfs.fat -S "$sector" -s 1 -F32 -h "$((offset/sector))" -C esp.fat "$((bytes/1024))"
  fat=$(blkid -p -s UUID -o value esp.fat)
  echo "$guid $fat" >>../root/fixture/association
  for i in 1 2 3; do
    read -r offset bytes guid <<<"${parts[i]}"
    ids[i]=$(cat /proc/sys/kernel/random/uuid)
    echo "$guid ${ids[i]}" >>../root/fixture/association
  done
  cp ../root/fixture/association "/evidence/$sector.association"
  cat >../root/etc/fstab <<FSTAB
UUID=${ids[1]} / ext4 defaults 0 1
UUID=${ids[2]} /home ext4 defaults 0 2
UUID=$fat /boot/efi vfat umask=0077 0 2
FSTAB
  for i in 1 2 3; do
    read -r offset bytes guid <<<"${parts[i]}"
    source=()
    if [[ $i == 1 ]]; then source=(-d ../root); fi
    mkfs.ext4 -qF -b 4096 -U "${ids[i]}" -E "offset=$offset" "${source[@]}" target.raw "$((bytes/4096))"
  done
  cp ../entry tilanux-fixture.conf
  echo "options root=UUID=${ids[1]} rw console=ttyS0,115200 panic=5 systemd.unit=observe.service systemd.mask=serial-getty@ttyS0.service systemd.log_target=console systemd.show_status=no" >>tilanux-fixture.conf
  mmd -i esp.fat ::EFI ::EFI/BOOT ::loader ::loader/entries ::fixture
  mcopy -i esp.fat /inputs/shim.efi ::EFI/BOOT/BOOTX64.EFI
  mcopy -i esp.fat /inputs/mokmanager.efi ::EFI/BOOT/mmx64.efi
  mcopy -i esp.fat "$manager" ::EFI/BOOT/grubx64.efi
  mcopy -i esp.fat ../loader.conf ::loader/loader.conf
  mcopy -i esp.fat tilanux-fixture.conf ::loader/entries/
  mcopy -i esp.fat "../root/boot/vmlinuz-$abi" ::fixture/linux
  mcopy -i esp.fat /inputs/installed.initramfs ::fixture/initrd
  fsck.fat -vn esp.fat
  read -r offset bytes guid <<<"${parts[0]}"
  dd if=esp.fat of=target.raw bs=1M seek="$((offset/1048576))" conv=sparse,notrunc status=none
  cp /usr/share/OVMF/OVMF_VARS_4M.fd vars.fd
  cpu=max
  if [[ -c /dev/kvm ]]; then cpu=host; fi
  for boot in first second; do
    log="/evidence/$sector-$boot.serial"
    result=0
    guest=(qemu-system-x86_64 -machine 'q35,accel=kvm:tcg' -cpu "$cpu" -m 5120 -smp 3 \
      -no-reboot -display none -nic none -vga virtio \
      -drive 'if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd' \
      -drive 'if=pflash,format=raw,file=vars.fd' -drive 'if=none,id=target,format=raw,file=target.raw' \
      -device "virtio-blk-pci,drive=target,bootindex=1,serial=TilanuxFixture,logical_block_size=$sector,physical_block_size=4096" \
      -drive 'if=none,id=spare,format=raw,file=spare.raw' \
      -device 'virtio-blk-pci,drive=spare,serial=TilanuxSpare')
    if [[ $sector == 512 && $boot == second ]]; then
      guest+=(-device virtio-keyboard-pci)
      timeout 420 python3 /ci/desktop.py "$log" "${guest[@]}" || result=$?
    else
      timeout 420 "${guest[@]}" -serial "file:$log" || result=$?
    fi
    tail -60 "$log"
    test "$result" = 0
    grep -aF "fsck.ext4 -a" "$log"
    grep -aF "Verified four roles on $sector/4096" "$log"
    if [[ $boot == first ]]; then grep -aF 'Mutable root verified' "$log"
    else grep -aF 'Cold boot verified' "$log"; fi
  done
  if [[ $sector == 512 ]]; then
    foreign_hash >/evidence/foreign.after
    sfdisk --dump target.raw | grep '^target.raw1 ' >/evidence/entry.after
    cmp /evidence/foreign.{before,after}
    cmp /evidence/entry.{before,after}
  fi
  sfdisk --dump spare.raw | diff -u spare.before -
  cd ..
done
