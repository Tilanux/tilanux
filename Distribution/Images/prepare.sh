#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
source /src/Images/snapshot.sh
sha256sum /var/lib/apt/lists/*InRelease >/indexes
apt-get install -yqq --no-install-recommends \
  xorriso mtools dosfstools util-linux mmdebstrap=1.5.7-1+deb13u1 apt-utils gpgv gnupg python3 python3-apt \
  python3-jsonschema systemd-boot-efi-amd64-signed=257.13-1~deb13u1 sbsigntool kmod acl libcap2-bin squashfs-tools zstd cpio xz-utils
