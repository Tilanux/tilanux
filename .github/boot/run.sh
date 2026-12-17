#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
export LC_ALL=C PYTHONPATH=/src/Releases
cmake -S /installation -DDISTRIBUTION=/src -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 3
ctest --test-dir build --output-on-failure
g++ -std=c++20 -Wall -Wextra -Wconversion -Werror -I/installation /ci/StorageCheck.cpp \
    build/libtilanux-storage.a -lfdisk -lblkid -o storage-check
dpkg-query -W >/evidence/builder
python3 /ci/verify-inputs.py
g++ -std=c++20 -Wall -Wextra -Wconversion -Werror -I/installation -I/src/Releases/native /ci/ReleaseCheck.cpp \
  build/libtilanux-install-engine.a build/libtilanux-storage.a -lfdisk -lblkid -larchive -lcurl -lcrypto -o check-release
python3 /ci/archive-fixtures.py
./check-release /inputs unsafe
mkdir root
tar --zstd --numeric-owner --acls --xattrs --xattrs-include='*' -xf /inputs/system.tar.zst -C root
cmp root/usr/lib/tilanux/release.json /inputs/installed.identity
abi=$(cat /inputs/abi)
cmp /inputs/installed.initramfs "root/boot/initrd.img-$abi"
mkdir -p root/var/lib/tilanux-recovery root/boot/efi root/fixture
cp /ci/observe /ci/desktop-check storage-check /inputs/kernel.deb /inputs/abi /packages/* root/fixture/
cp /ci/observe.service root/etc/systemd/system/
bash /ci/firmware.sh
