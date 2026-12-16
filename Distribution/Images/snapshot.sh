#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Source only inside the pinned, disposable construction container.
set -euo pipefail
export LC_ALL=C DEBIAN_FRONTEND=noninteractive
test "$(dpkg --print-architecture)" = amd64
test -f /.dockerenv
snapshot=20261215T000000Z
base=bfacad4ca61899ce20d4a0d439f29339f66541561b67506364efb88e27dee870
security=9186a1306695eeed077108632f68f67712c0b06d639e42675940721f88b06290
key=/usr/share/keyrings/debian-archive-keyring.gpg
mv /etc/apt/sources.list.d/debian.sources /tmp/
echo "deb [signed-by=$key] http://deb.debian.org/debian trixie main" >/etc/apt/sources.list
echo 'Acquire::Retries "3";' >/etc/apt/apt.conf.d/80retry
apt-get -qq update --error-on=any
echo "$base  /var/lib/apt/lists/deb.debian.org_debian_dists_trixie_InRelease" | sha256sum -c -
apt-get -yqq --no-install-recommends install ca-certificates
# Frozen security archive only. Pin the signed release itself before use.
cat >/etc/apt/sources.list <<SOURCES
deb [signed-by=$key] https://deb.debian.org/debian trixie main contrib non-free-firmware
deb [signed-by=$key check-valid-until=no] https://snapshot.debian.org/archive/debian-security/$snapshot/ trixie-security main contrib non-free-firmware
deb-src [signed-by=$key check-valid-until=no] https://snapshot.debian.org/archive/debian-security/$snapshot/ trixie-security main
SOURCES
apt-get -qq update --error-on=any
cd /var/lib/apt/lists
echo "$base  deb.debian.org_debian_dists_trixie_InRelease" | sha256sum -c -
echo "$security  snapshot.debian.org_archive_debian-security_${snapshot}_dists_trixie-security_InRelease" | sha256sum -c -
cd - >/dev/null
