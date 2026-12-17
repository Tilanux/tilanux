#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
export LC_ALL=C PYTHONPATH=/src/Releases
cmake -S /installation -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 3
ctest --test-dir build --output-on-failure
g++ -std=c++20 -Wall -Wextra -Wconversion -Werror -I/installation /ci/StorageCheck.cpp \
    build/libtilanux-storage.a -lfdisk -lblkid -o storage-check
dpkg-query -W >/evidence/builder
python3 - <<'PY'
from release import verify, Path, identifier
root = Path('/inputs')
revision, sequence = Path('/evidence/construction').read_text().split()
verify(root, root / 'verification.pem',
       dict(id=identifier('0.1.1', int(sequence)), architecture='amd64', channel='candidate',
            sequence=int(sequence), version='0.1.1', revision=revision), 'construction', 0)
PY
mkdir root
tar --zstd --numeric-owner --acls --xattrs --xattrs-include='*' -xf /inputs/installed.tar.zst -C root
cmp root/usr/lib/tilanux/release.json /inputs/installed.identity
abi=$(cat /inputs/abi)
cmp /inputs/installed.initramfs "root/boot/initrd.img-$abi"
mkdir -p root/etc/systemd/system/multi-user.target.wants root/var/lib/tilanux-recovery root/boot/efi root/fixture
cp /ci/observe storage-check /inputs/kernel.deb /inputs/abi /packages/* root/fixture/
cp /ci/observe.service root/etc/systemd/system/
ln -s ../observe.service root/etc/systemd/system/multi-user.target.wants/
bash /ci/firmware.sh
