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
sha256sum recovery.iso >/evidence/recovery/iso.sha256
cp /usr/share/OVMF/OVMF_VARS_4M.fd vars.fd
truncate -s 64G target.raw
printf 'label: gpt\nstart=1MiB,size=96MiB,type=U\n' | sfdisk target.raw
mkfs.fat -F32 -s 1 -C foreign.fat 98304
mmd -i foreign.fat ::EFI ::EFI/Microsoft
echo 'Foreign ESP fixture' >sentinel
mcopy -i foreign.fat sentinel ::EFI/Microsoft/sentinel
dd if=foreign.fat of=target.raw bs=1M seek=1 conv=notrunc,sparse status=none
foreign() {
    sfdisk --dump target.raw | grep '^target.raw1 '
    dd if=target.raw bs=1M skip=1 count=96 status=none | sha256sum
}
foreign >/evidence/foreign
esp=target.raw@@$((97*1048576))
guest+=(-device virtio-vga,xres=1280,yres=800
        -drive if=none,format=raw,id=target,file=target.raw,discard=unmap
        -device virtio-blk-pci,drive=target,serial=TilanuxInstallFixture,physical_block_size=4096)
external() {
    python3 /ci/install.py "$1" "${guest[@]}" -nic none -boot order=d \
        -drive file=recovery.iso,media=cdrom,readonly=on,format=raw
    foreign | diff -u /evidence/foreign -
    sfdisk --json target.raw >"/evidence/$1.json"
    test "$(grep -c '"node"' "/evidence/$1.json")" = 5
}
# Add only a separate CI observer initrd. Boot the actual files and
# generated options on the installed ESP with the optical media absent.
observe_entry() {
    local name=$1 archive=$2
    mcopy -i "$esp" -o "$archive" ::observer
    mtype -i "$esp" "::loader/entries/$name.conf" | tr -d '\r' >original
    sed -e '/^initrd .*observer/d' -e '/^options/i initrd /observer' -e '/^options/s/$/ console=tty0 console=ttyS0,115200/' original >entry
    mcopy -i "$esp" -o entry "::loader/entries/$name.conf"
    printf "default %s.conf\ntimeout 0\neditor no\n" "$name" >loader.conf
    mcopy -i "$esp" -o loader.conf ::loader/loader.conf
}
installed() {
    local mode=$1
    mkdir -p normal/conf/conf.d normal/fixture
    cat >normal/conf/conf.d/zz-observe <<'CONFIG'
cat >>/scripts/init-premount/ORDER <<'PREMOUNT'
mkdir -p /run/systemd/system/multi-user.target.wants
cp -r /fixture /run/
cp /fixture/observe.service /run/systemd/system/
ln -s ../observe.service /run/systemd/system/multi-user.target.wants/observe.service
PREMOUNT
CONFIG
    cp /ci/installed-check normal/fixture/observe
    cp /packages/* normal/fixture/
    sed -e 's|=/fixture|=/run/fixture|g' -e 's| /fixture| /run/fixture|g' \
        -e '/^Requires=/d' -e 's/After=multi-user.target/After=local-fs.target/' /ci/observe.service >normal/fixture/observe.service
    echo "$mode" >normal/fixture/mode
    (cd normal && find . -print0 | cpio --null -o -H newc >../installed-observer)
    observe_entry tilanux installed-observer
    timeout 480 "${guest[@]}" -nic none -serial "file:/evidence/$mode.boot"
    grep -a "Installed $mode verified" "/evidence/$mode.boot" || { tail -n 55 "/evidence/$mode.boot"; exit 1; }
    foreign | diff -u /evidence/foreign -
}
online() {
    observe_entry "tilanux-recovery-$token" observer
    python3 /ci/install.py "$1" "${guest[@]}" -nic user,model=virtio-net-pci
    foreign | diff -u /evidence/foreign -
    sfdisk --json target.raw >"/evidence/$1.json"
}
external fresh
installed fresh
external preserve
installed preserve
python3 - <<'PY' &
import http.server, ssl
from functools import partial
server = http.server.ThreadingHTTPServer(('127.0.0.1',8443), partial(http.server.SimpleHTTPRequestHandler,directory='/work/installation'))
context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain('/work/observe/fixture/ca.pem', '/work/server.key')
server.socket = context.wrap_socket(server.socket, server_side=True)
server.serve_forever()
PY
server=$!
trap 'kill "$server"' EXIT
online clean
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
