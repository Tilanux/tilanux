#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Resolve without the builder's installed database. Only the resulting signed
# local archive is available when package scripts run during composition.
set -euo pipefail
export LC_ALL=C DEBIAN_FRONTEND=noninteractive
cd /work
dpkg-query -W -f='${binary:Package}\t${Version}\t${source:Package}\t${source:Version}\n' >builder
cp /packages/inputs package-inputs
cp /packages/dists/trixie-candidate/manifest.tsv components.tsv
echo 'deb [signed-by=/packages/construction.gpg] copy:/packages trixie-candidate main' \
  >/etc/apt/sources.list.d/construction.list
sed -n '/^deb /s/^deb /deb-src /p' /etc/apt/sources.list >/etc/apt/sources.list.d/source.list
sed -i '/^deb-src /d' /etc/apt/sources.list
apt-get -qq update --error-on=any
sha256sum -c /indexes
cp /indexes indexes
mkdir -p pool/partial dists/trixie/main/binary-amd64
touch empty
for role in installed recovery; do
  awk '!/^#/ {for(i=1;i<=NF;i++) print $i}' /src/Images/{common,"$role"}.list | sort -u >"$role.include"
  mapfile -t wanted <"$role.include"
  apt-get -y --no-install-recommends --download-only \
    -o Dir::State::status=/work/empty -o Dir::Cache::archives=/work/pool \
    install '?essential' "${wanted[@]}"
done
# Resolve the actual signed binary dependency instead of encoding a Debian ABI.
images=(pool/linux-image-[0-9]*-amd64_*.deb)
test "${#images[@]}" = 1
image=$(dpkg-deb -f "${images[0]}" Package)
version=$(dpkg-deb -f "${images[0]}" Version)
dpkg-deb -f pool/linux-image-amd64_*.deb Depends | grep -Fx "$image (= $version)"
dpkg-deb -f "${images[0]}" Source | grep -E '^linux-signed-amd64( |$)'
echo "${image#linux-image-}" >abi
apt-ftparchive packages pool >dists/trixie/main/binary-amd64/Packages
apt-ftparchive -o APT::FTPArchive::Release::Suite=trixie \
  -o APT::FTPArchive::Release::Codename=trixie \
  -o APT::FTPArchive::Release::Architectures=amd64 \
  -o APT::FTPArchive::Release::Components=main release dists/trixie >Release
mv Release dists/trixie/
GNUPGHOME=$(mktemp -d)
export GNUPGHOME
gpg --batch --passphrase '' --quick-generate-key 'Tilanux frozen build inputs' rsa3072 sign 0
gpg --export >closure.gpg
gpg --batch --clearsign -o dists/trixie/InRelease dists/trixie/Release
gpgv --keyring /work/closure.gpg dists/trixie/InRelease
python3 /src/Images/sources.py
du -sh pool
