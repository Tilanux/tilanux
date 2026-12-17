#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
cd /work
abi=$(cat abi)
dpkg-deb -x /out/kernel.deb /work/stock
for role in installed recovery; do
  cmp "/work/stock/boot/vmlinuz-$abi" "/$role/boot/vmlinuz-$abi"
  cmp "/work/stock/boot/config-$abi" "/$role/boot/config-$abi"
  diff -qr "/work/stock/usr/lib/modules/$abi/kernel" "/$role/usr/lib/modules/$abi/kernel"
done
headers=/installed/usr/src/linux-headers-$abi
test "$(cat "$headers/include/config/kernel.release")" = "$abi"
for role in installed recovery; do
  (
    cd /$role/usr/lib/modules
    test "$(ls)" = "$abi"
    find "$abi/kernel" -name '*.ko*' -type f -print0 | sort -z | xargs -0 sha256sum >"/out/$role.modules"
    find "$abi/kernel" -name '*.ko*' -type f -print0 | xargs -0 modinfo -F vermagic | sort -u >"/out/$role.vermagic"
    test "$(wc -l <"/out/$role.vermagic")" = 1
    grep -F "$abi " "/out/$role.vermagic"
    find "$abi/kernel" -name '*.ko*' -type f -print0 | xargs -0 modinfo -F signer | sort -u >"/out/$role.signers"
    test "$(wc -l <"/out/$role.signers")" = 1
    grep -E '^.+$' "/out/$role.signers"
    test "$(wc -l <"/out/$role.modules")" = "$(wc -l <"$abi/modules.order")"
    wc -l "/out/$role.modules"
  )
done
cmp /out/{installed,recovery}.modules
