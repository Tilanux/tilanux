#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Sourced only by the disposable Recovery firmware job.
set -euo pipefail
test -f /.dockerenv
test "$PWD" = /work
test ! -e target.raw
test -c /dev/kvm
cd /work
sha256sum product.iso >/evidence/recovery/iso.sha256
logical=512
if [[ ${MODE:-} == interruption ]]; then logical=4096; fi
if [[ $MODE == secure ]]; then
    cp /usr/share/OVMF/OVMF_VARS_4M.ms.fd vars.fd
else
    cp /usr/share/OVMF/OVMF_VARS_4M.fd vars.fd
fi
truncate -s 64G target.raw
if [[ $logical == 512 ]]; then
    printf 'label: gpt\nstart=1MiB,size=96MiB,type=U\n' | sfdisk target.raw
    mkfs.fat -F32 -s 1 -C foreign.fat 98304
    mmd -i foreign.fat ::EFI ::EFI/Microsoft
    echo 'Foreign ESP fixture' >sentinel
    mcopy -i foreign.fat sentinel ::EFI/Microsoft/sentinel
    if [[ $MODE == secure ]]; then
        mmd -i foreign.fat ::EFI/Microsoft/Boot
        mcopy -i foreign.fat /inputs/shim.efi ::EFI/Microsoft/Boot/bootmgfw.efi
    fi
    dd if=foreign.fat of=target.raw bs=1M seek=1 conv=notrunc,sparse status=none
fi
foreign() {
    if [[ $logical == 4096 ]]; then return; fi
    sfdisk --dump target.raw | grep '^target.raw1 '
    dd if=target.raw bs=1M skip=1 count=96 status=none | sha256sum
}
foreign >/evidence/foreign
esp=target.raw@@$((97*1048576))
if [[ $logical == 4096 ]]; then esp=target.raw@@1048576; fi
guest+=(-device virtio-vga,xres=1280,yres=800
        -drive if=none,format=raw,id=target,file=target.raw,discard=unmap
        -device virtio-blk-pci,drive=target,serial=TilanuxCI,physical_block_size=4096,logical_block_size=$logical)
external() {
    if [[ $1 != fresh && $1 != fresh-interrupt ]]; then
        # OVMF correctly prefers the newly created installed entry. Simulate
        # selecting the DVD once without replacing the guest's BootOrder.
        python3 - <<'SELECT'
from pathlib import Path
import re
from virt.firmware.varstore import autodetect
store = autodetect.open_varstore("vars.fd")
variables = store.get_varlist()
# OVMF prunes its automatic optical option while the DVD is absent.
# Reuse the path seen on the first successful boot in an unused test slot.
original = autodetect.open_varstore("optical.fd").get_varlist()
optical = [entry for name, entry in original.items()
           if re.fullmatch(r"Boot[0-9A-Fa-f]{4}", name) and "QEMU DVD-ROM".encode("utf-16-le") in entry.data]
assert len(optical) == 1, sorted(original.keys())
index = next(n for n in range(0xF100, 0xFFFE) if f'Boot{n:04X}' not in variables)
entry = variables.create(f'Boot{index:04X}')
entry.attr = optical[0].attr
entry.data = optical[0].data
variables.set_boot_next(index)
store.write_varstore("once.fd", variables)
updated = autodetect.open_varstore("once.fd").get_varlist()
assert updated["BootOrder"].data == variables["BootOrder"].data
Path("once.fd").replace("vars.fd")
SELECT
    fi
    local options=() medium=observed.iso
    if [[ $MODE == secure || ( $1 == preserve && ${COMPONENT_ONLY:-false} != true ) ]]; then
        medium=product.iso
    fi
    echo "$medium" >"/evidence/$1.medium"
    if [[ $1 == changed ]]; then
        truncate -s 64M late.raw
        options=(-device pcie-root-port,id=lateport,chassis=12 -drive if=none,id=late,format=raw,file=late.raw)
    fi
    MEDIUM=$medium python3 /ci/install.py "$1" "${guest[@]}" "${options[@]}" -nic none -boot order=d \
        -drive file=$medium,media=cdrom,readonly=on,format=raw
    if [[ $1 == fresh || $1 == fresh-interrupt ]]; then cp vars.fd optical.fd; fi
    foreign | diff -u /evidence/foreign -
    sfdisk --sector-size "$logical" --json target.raw >"/evidence/$1.json"
}
# Add only a separate CI observer initrd. Boot the actual files and
# generated options on the installed ESP with the optical media absent.
observe_entry() {
    local name=$1 archive=$2
    if [[ $name == tilanux ]]; then
        name=tilanux-$abi
        grep -Fx 'default tilanux-[0-9]*.conf' <(mtype -i "$esp" ::loader/loader.conf | tr -d '\r')
    fi
    mcopy -i "$esp" -o "$archive" "::observer-$name"
    mtype -i "$esp" "::loader/entries/$name.conf" | tr -d '\r' >original
    sed -e '/^initrd .*observer-/d' -e "/^initrd /a initrd /observer-$name" original >entry
    grep -Fx "initrd /observer-$name" entry
    grep -w 'splash' entry
    if [[ $name == tilanux-$abi ]]; then
        sed -i '/^options/s/ systemd.unit=observe.service//g' entry
        if [[ ${mode:-} == faults ]]; then sed -i '/^options/s/$/ systemd.unit=observe.service/' entry; fi
    fi
    mcopy -i "$esp" -o entry "::loader/entries/$name.conf"
}
# Retain the fresh credential only in memory between the two boots.
credential=$(python3 -c 'import secrets,string;print("".join(secrets.choice(string.ascii_lowercase) for _ in range(18)))')
installed() {
    local mode=$1
    mkdir -p normal/conf/conf.d normal/fixture
    cat >normal/conf/conf.d/zz-observe <<'CONFIG'
cat >>/scripts/init-premount/ORDER <<'PREMOUNT'
mkdir -p /run/systemd/system
cp -r /fixture /run/
cp /fixture/observe.service /run/systemd/system/
mkdir -p /run/systemd/system/graphical.target.wants
ln -s ../observe.service /run/systemd/system/graphical.target.wants/observe.service
PREMOUNT
CONFIG
    cp /ci/installed-check normal/fixture/observe
    echo "$MODE" >normal/fixture/suite
    cp /packages/* normal/fixture/
    # Keep kernel and PID 1 output off the assertion channel, including
    # shutdown messages emitted while the final line is still draining.
    sed -e 's|/dev/ttyS0|/dev/ttyS1|' -e 's|=/fixture|=/run/fixture|g' -e 's| /fixture| /run/fixture|g' \
        /ci/observe.service >normal/fixture/observe.service
    echo "$mode" >normal/fixture/mode
    (cd normal && find . -print0 | cpio --null -o -H newc >../installed-observer)
    observe_entry tilanux installed-observer
    local network=none
    if [[ $logical == 4096 && $mode == fresh ]]; then network=user,model=virtio-net-pci; fi
    SETUP_CREDENTIAL=$credential timeout 480 python3 /ci/setup.py "$mode" "$logical" "${guest[@]}" -nic "$network" -serial "file:/evidence/$mode.kernel"
    if [[ $mode == faults ]]; then
        grep -a "Checked locked account" /evidence/faults.boot
        foreign | diff -u /evidence/foreign -
        return
    fi
    grep -a "Installed $mode verified" "/evidence/$mode.boot" || { tail -n 55 "/evidence/$mode.boot"; exit 1; }
    foreign | diff -u /evidence/foreign -
}
online() {
    observe_entry "tilanux-recovery-$token" observer
    # Exercise the actual hidden-menu Space path for each explicit manual boot.
    export SELECT_RECOVERY=1
    echo "$1" >mode
    local options=()
    if [[ $1 == clock ]]; then options=(-rtc base=2020-01-01T00:00:00); fi
    python3 /ci/install.py "$1" "${guest[@]}" -nic user,model=virtio-net-pci "${options[@]}"
    unset SELECT_RECOVERY
    foreign | diff -u /evidence/foreign -
    sfdisk --sector-size "$logical" --json target.raw >"/evidence/$1.json"
}
python3 /ci/serve.py &
server=$!
trap 'kill "$server"' EXIT
roles() {
    python3 /ci/roles.py "$1" "$2" "$3" "$logical"
}
if [[ $MODE == secure ]]; then
    source /ci/secure.sh
    exit 0
elif [[ $logical == 4096 ]]; then
    external fresh-interrupt
    roles fresh-interrupt - -
    external fresh-retry
    roles fresh-retry fresh-interrupt -
    installed fresh
    online preserve
    roles preserve fresh-retry system
    installed preserve
    # Remove the System superblock and its first block group, leaving
    # every other role intact. Only the known disposable raw file is used.
    python3 - <<'DAMAGE'
import json
from pathlib import Path
table = json.loads(Path('/evidence/preserve.roles').read_text())['table']
part = table['partitions'][1]
assert table['sectorsize'] == 4096 and part['size'] * 4096 >= 32 * 1024**3
with Path('target.raw').open('r+b') as disk:
    disk.seek(part['start'] * 4096)
    disk.write(bytes(16 * 1024**2))
DAMAGE
    external reconcile
    roles reconcile preserve system
    installed reconcile
    external clean-interrupt
    roles clean-interrupt reconcile system,data
    external clean-config-interrupt
    roles clean-config-interrupt clean-interrupt -
    external clean-boot-interrupt
    roles clean-boot-interrupt clean-config-interrupt -
    external clean-retry
    roles clean-retry clean-boot-interrupt -
else
    external fresh
    roles fresh - -
    installed faults
    installed fresh
    external preserve
    roles preserve fresh system
    installed preserve
    external busy
    roles busy preserve -
    external changed
    roles changed preserve -
    for failure in bad-signature clock capacity truncated hash clean-cancel; do
        online "$failure"
        roles "$failure" preserve -
    done
    online clean-transfer
    roles clean-transfer preserve system
    online clean-online-interrupt
    roles clean-online-interrupt clean-transfer data
    online clean-retry
    roles clean-retry clean-online-interrupt -
fi
installed clean
sha256sum -c /evidence/recovery/iso.sha256
for mode in fresh preserve clean; do
    grep -a 'Identity ' "/evidence/$mode.boot" | tail -1
done

python3 - <<'CHECK'
from pathlib import Path
import re
def state(mode):
    text=Path('/evidence/'+mode+'.boot').read_text(errors='replace')
    install,machine,inode=re.search(r'^Identity (.*)$',text,re.M)[1].split()
    esp,root,data,recovery=re.search(r'^Volumes (.*)$',text,re.M)[1].split()
    content=re.findall(r'^(?:Owner |[a-f0-9]{64}  ).*$',text,re.M)
    return (install,machine,inode,esp,root,data,recovery,content)
a,b,c=map(state,['fresh','preserve','clean'])
assert len(a[7]) == 12 and a[7] == b[7] and not c[7]
for i in [2,3,6]:
    assert a[i] == b[i] == c[i]
for i in [0,5]:
    assert a[i] == b[i] != c[i]
for i in [1,4]:
    assert len({a[i],b[i],c[i]}) == 3
print('Compared installation, machine, inode, four filesystems and user content')
CHECK
