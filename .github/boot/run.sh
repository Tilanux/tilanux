#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
export LC_ALL=C PYTHONPATH=/src/Releases
cmake -S /src/Deployment -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j 3
dpkg-query -W > /evidence/builder
python3 - <<'PY'
from release import verify, Path, identifier
root = Path('/inputs')
verify(root, root / 'verification.pem',
       dict(id=identifier('0.1.1', 4001), architecture='amd64', channel='candidate', sequence=4001,
            version='0.1.1', revision='9a9fdd72203b41456578b716cb4acaffe6b37966'), 'construction', 0)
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
