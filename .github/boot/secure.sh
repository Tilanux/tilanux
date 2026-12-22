#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
test -f /.dockerenv
test "$PWD" = /work
test "$MODE" = secure
# Before enrollment the installed loader must be rejected by Debian shim.
cp vars.fd blank.fd
sha256sum /inputs/{shim.efi,mokmanager.efi,external.efi,installed.efi,tilanux.der,stock.kernel} > /evidence/boot-inputs.sha256
cp external.fat untrusted.fat
mcopy -o -i untrusted.fat /inputs/installed.efi ::EFI/BOOT/grubx64.efi
timeout 60 python3 /ci/refusal.py unenrolled "${guest[@]}" -nic none \
    -drive if=none,id=reject,file=untrusted.fat,format=raw,readonly=on \
    -device virtio-blk-pci,drive=reject,bootindex=1
cp blank.fd vars.fd
# Inspect lockdown and mount state separately from the untouched MOK and install boots.
timeout 240 python3 /ci/install.py audit "${guest[@]}" -nic none -boot order=d \
    -drive file=observed.iso,media=cdrom,readonly=on,format=raw
foreign | diff -u /evidence/foreign -
cp blank.fd vars.fd
timeout 320 python3 /ci/enroll.py "${guest[@]}" -nic none -boot order=d \
    -drive file=product.iso,media=cdrom,readonly=on,format=raw
foreign | diff -u /evidence/foreign -
test "$(sfdisk --json target.raw | jq '.partitiontable.partitions | length')" = 1
external fresh
roles fresh - -
installed fresh

# The full independent firmware selection test never executes Windows.
# Both synthetic paths use the Microsoft-signed Debian shim for direct firmware trust.
truncate -s 112M other.raw
printf 'label: gpt\nstart=1MiB,size=96MiB,type=U\n' | sfdisk other.raw
dd if=foreign.fat of=other.raw bs=1M seek=1 conv=notrunc,sparse status=none
sha256sum other.raw > /evidence/other.sha256
python3 /ci/choices.py "${guest[@]}" -nic none
sha256sum -c /evidence/other.sha256
foreign | diff -u /evidence/foreign -

# Keep the package cache off the ESP so its measured staging headroom
# remains the same as on an installed machine.
cp /ci/maintenance normal/fixture/observe
cp /inputs/abi normal/fixture/
mkdir maintenance-packages
cp /inputs/{kernel.deb,loader.deb,tools.deb,theme.deb} /kernels/*deb maintenance-packages/
(cd maintenance-packages && sha256sum *.deb >SHA256SUMS)
xorriso -as mkisofs -R -V MAINTENANCE -o maintenance.iso maintenance-packages
sed -i 's/^TimeoutStartSec=.*/TimeoutStartSec=9min/' normal/fixture/observe.service
prior=tilanux-6.12.117+deb13-amd64
for phase in update previous cut copying retry; do
    # Boot straight from the interrupted disk. Writing a new observer with
    # mtools before the guest has checked the FAT can reuse dirty clusters.
    if [[ $phase != retry && $phase != copying ]]; then
        echo "$phase" >normal/fixture/phase
        (cd normal && find . -print0 | cpio --null -o -H newc >../installed-observer)
        if [[ $phase == previous ]]; then
            observe_entry "$prior" installed-observer
        else
            observe_entry tilanux installed-observer
        fi
    fi
    timeout 570 python3 /ci/maintenance.py "$phase" "${guest[@]}" -nic none -serial "file:/evidence/$phase.kernel" \
        -drive file=maintenance.iso,media=cdrom,readonly=on,format=raw
    if [[ $phase == previous ]]; then
        mcopy -o -i "$esp" original "::loader/entries/$prior.conf"
    fi
    foreign | diff -u /evidence/foreign -
done

# Exercise the production entry without an observer, then boot the normal default.
python3 /ci/oneshot.py maintenance "${guest[@]}" -nic none -drive file=maintenance.iso,media=cdrom,readonly=on,format=raw
foreign | diff -u /evidence/foreign -
mtype -i "$esp" "::loader/entries/tilanux-$abi.conf" | tr -d '\r' >normal.entry
linux=$(awk '$1=="linux" { print $2 }' normal.entry)
[[ $linux == /kernels/*/linux ]]
mcopy -i "$esp" "::$linux" kernel.accepted
cmp kernel.accepted /inputs/stock.kernel
cp kernel.accepted modified
printf 'broken' | dd of=modified bs=1 seek=1048576 conv=notrunc status=none
mcopy -o -i "$esp" modified "::$linux"
timeout 100 python3 /ci/refusal.py kernel "${guest[@]}" -nic none
mcopy -o -i "$esp" kernel.accepted "::$linux"
# After one-shot consumption, the same default must reach normal LoginWindow.
cp /ci/installed-check normal/fixture/observe
echo preserve >normal/fixture/mode
echo return >normal/fixture/phase
(cd normal && find . -print0 | cpio --null -o -H newc >../installed-observer)
observe_entry tilanux installed-observer
SETUP_CREDENTIAL=$credential timeout 480 python3 /ci/setup.py preserve "$logical" "${guest[@]}" \
    -nic none -serial file:/evidence/return.kernel
foreign | diff -u /evidence/foreign -
python3 /ci/oneshot.py settings "${guest[@]}" -nic none
foreign | diff -u /evidence/foreign -
sha256sum -c /evidence/recovery/iso.sha256

# The same Secure Boot guest now consumes actual versioned Recovery packages.
echo apt >mode
bash /ci/recovery-archive.sh
cp /ci/recovery-maintenance normal/fixture/observe
cp /evidence/{maintenance.gpg,image-1.binding,image-2.binding} observe/fixture/ca.pem normal/fixture/
cp /inputs/recovery.binding normal/fixture/
cp /inputs/coordinator.deb normal/fixture/
check_maintenance() {
    local phase=$1
    # Reboot from exactly the disk interrupted by the preceding cut.
    if [[ $phase == unpack || $phase == activate || $phase == retire || $phase == residual ]]; then
        echo "$phase" >normal/fixture/phase
        (cd normal && find . -print0 | cpio --null -o -H newc >../installed-observer)
        observe_entry tilanux installed-observer
    fi
    timeout 570 python3 /ci/maintenance.py "$phase" "${guest[@]}" -nic user,model=virtio-net-pci \
        -serial "file:/evidence/$phase.kernel"
    foreign | diff -u /evidence/foreign -
}
for phase in unpack configure efi predecessor; do
    check_maintenance "$phase"
done
python3 /ci/oneshot.py predecessor "${guest[@]}" -nic user,model=virtio-net-pci
check_maintenance activate
python3 /ci/oneshot.py replacement "${guest[@]}" -nic user,model=virtio-net-pci
check_maintenance retire
# A real offline reinstall replaces the dpkg database. Keep the previous
# runtime independently bootable until the media's own version boots.
external clean
roles clean fresh system,data
installed clean
cp /ci/recovery-maintenance normal/fixture/observe
python3 /ci/oneshot.py reinstated "${guest[@]}" -nic none
check_maintenance residual
sha256sum -c /evidence/recovery/iso.sha256
