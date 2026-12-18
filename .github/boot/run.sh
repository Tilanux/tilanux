#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
export LC_ALL=C PYTHONPATH=/src/Releases
cmake -S /installation -DDISTRIBUTION=/src -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 3
ctest --test-dir build --output-on-failure
g++ -std=c++20 -Wall -Wextra -Wconversion -Werror -I/installation -I/src/RecoveryDeployment/Storage /ci/StorageCheck.cpp \
    build/storage/libtilanux-storage.a -lfdisk -lblkid -o storage-check
dpkg-query -W >/evidence/builder
python3 /ci/verify-inputs.py
g++ -std=c++20 -Wall -Wextra -Wconversion -Werror -I/installation -I/src/RecoveryDeployment/Storage -I/src/Releases/native /ci/ReleaseCheck.cpp \
  build/libtilanux-install-engine.a build/storage/libtilanux-storage.a -lfdisk -lblkid -larchive -lcurl -lcrypto -lefiboot -o check-release
python3 /ci/archive-fixtures.py
mkdir -p metadata/{extracted/lost+found,tree/{usr/lib/tilanux,var/lib/dpkg}}
(
  cd metadata/tree
  echo fixture >usr/lib/tilanux/release.json
  echo status >var/lib/dpkg/status
  echo sample >'résumé'
  chown 1821:1822 'résumé'
  chmod 0640 'résumé'
  setfacl -m u:1823:r 'résumé'
  setfattr -n user.tilanux -v sample 'résumé'
  ln 'résumé' hardlink
  ln -s 'résumé' symbolic
  truncate -s 32M sparse
  cp /usr/bin/true capability
  setcap cap_net_raw=ep capability
  tar --format=posix --pax-option=delete=atime,delete=ctime --sort=name --numeric-owner --sparse \
    --acls --xattrs --xattrs-include='*' -cf - . | zstd -15 -o ../system.tar.zst
)
./check-release /inputs unsafe
(
  cd metadata/extracted
  test "$(stat -c %u:%g:%a résumé)" = 1821:1822:640
  test résumé -ef hardlink
  test "$(readlink symbolic)" = résumé
  test "$(stat -c %s sparse)" = 33554432
  test "$(stat -c %b sparse)" = 0
  test "$(getfattr --only-values -n user.tilanux résumé)" = sample
  getfacl -cn résumé | grep -Fx user:1823:r--
  getcap capability | grep -F cap_net_raw=ep
  echo 'Checked numeric owner, mode, links, sparse file, ACL, xattr, capability and UTF-8 filename'
)
mkdir root
tar --zstd --numeric-owner --acls --xattrs --xattrs-include='*' -xf /inputs/system.tar.zst -C root
cmp root/usr/lib/tilanux/release.json /inputs/installed.identity
abi=$(cat /inputs/abi)
cmp /inputs/installed.initramfs "root/boot/initrd.img-$abi"
mkdir -p root/var/lib/tilanux-recovery root/boot/efi root/fixture
cp /ci/observe /ci/desktop-check storage-check /inputs/kernel.deb /inputs/abi /packages/* root/fixture/
cp /ci/observe.service root/etc/systemd/system/
bash /ci/firmware.sh
