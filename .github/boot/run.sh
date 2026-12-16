#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
export LC_ALL=C PYTHONPATH=/src/Releases
cmake -S /src/Deployment -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j 3
ctest --test-dir build --output-on-failure
dpkg-query -W > /evidence/builder
python3 - <<'PY'
from release import verify, Path, identifier
root = Path('/inputs')
verify(root, root / 'verification.pem',
       dict(id=identifier('0.1.1', 7001), architecture='amd64', channel='candidate', sequence=7001,
            version='0.1.1', revision='1e449dcdd5d8501c33fd5270deba798af8e01e1e'), 'construction', 0)
PY
for role in installed recovery; do
  mkdir "$role"
  tar --zstd --numeric-owner --acls --xattrs --xattrs-include='*' -xf "/inputs/$role.tar.zst" -C "$role"
  cmp "$role/usr/lib/tilanux/release.json" "/inputs/$role.identity"
  find "$role/var" -maxdepth 3 -printf '%m %U %G %p %l\n' | sort >"/evidence/$role.state"
  find "$role/usr" -name ostree-prepare-root
  ls -l "$role" "$role/boot"
  du -sh "$role"
done
find /manager -type f
df -h .
umask 077
mkdir keys trust
python3 - <<'PY'
from base64 import b64encode
from nacl.bindings import crypto_sign_keypair
from pathlib import Path
public, secret = crypto_sign_keypair()
Path('keys/commit').write_bytes(b64encode(secret) + b'\n')
Path('trust/commit.pub').write_bytes(b64encode(public) + b'\n')
PY
for role in boot release; do
  openssl req -x509 -newkey rsa:3072 -noenc -days 2 -subj "/CN=Tilanux isolated test $role" \
    -out "trust/$role.pem" -keyout "keys/$role" 2>keys/generation
done
openssl x509 -in trust/release.pem -pubkey -noout >trust/release.pub
umask 022
chmod 644 trust/*
cp trust/* /evidence/
guid=$(cat /proc/sys/kernel/random/uuid)
virt-fw-vars -i /usr/share/OVMF/OVMF_VARS_4M.fd -o secure.fd --secure-boot \
  --set-pk "$guid" trust/boot.pem --add-kek "$guid" trust/boot.pem --add-db "$guid" trust/boot.pem
sbsign --key keys/boot --cert trust/boot.pem --output manager.efi /usr/lib/systemd/boot/efi/systemd-bootx64.efi
sbverify --cert trust/boot.pem manager.efi
bash /src/Boot/UEFI/compose.sh
df -h .
bash /ci/firmware.sh
