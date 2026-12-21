#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Only the isolated OVMF candidate network can reach this test archive.
set -euo pipefail
test -f /.dockerenv
test "$PWD" = /work
test ! -e /recovery
export PYTHONPATH=/src/Releases
GITHUB_SHA=$(awk '{print $1}' /evidence/construction)
SOURCE_DATE_EPOCH=$(jq -r .built /inputs/release.json)
export GITHUB_SHA SOURCE_DATE_EPOCH
base=$(jq -r .identity.sequence /inputs/release.json)
archive=/work/installation/archive
mkdir -p "$archive"/{pool,dists/trixie-candidate/main/binary-amd64} /out
cp /inputs/recovery.deb "$archive/pool/initial.deb"
cp /inputs/abi abi
abi=$(cat abi)
unsquashfs -no-progress -processors 2 -d /recovery /inputs/recovery.squashfs
# Build distinct bootable images with the real production packaging path.
# Preserve the verified stock initramfs prefix and regenerate its final
# identity member for each new SquashFS.
cp /inputs/stock.kernel /out/
for revision in 1 2; do
    export SEQUENCE=$((base+revision))
    python3 /src/Releases/release.py identity >/out/recovery.identity
    cp /out/recovery.identity /recovery/usr/lib/tilanux/release.json
    mkdir -p /recovery/boot
    cp "stock/boot/config-$abi" /recovery/boot/
    head -c "$(cat /inputs/recovery.initrd-size)" /inputs/recovery.initramfs >/out/recovery.initramfs
    bash /src/Images/squash.sh
    bash /src/Images/recovery-package.sh
    mv image "image-$revision"
    mv coordinator "coordinator-$revision"
    mv /out/recovery.deb "$archive/pool/image-$revision.deb"
    if [[ $revision == 1 ]]; then
        mv /out/coordinator.deb "$archive/pool/coordinator.deb"
    fi
    cp /out/recovery.binding "/evidence/image-$revision.binding"
    mv /out/recovery.squashfs "/work/image-$revision.squashfs"
done
cd "$archive"
suite=trixie-candidate
apt-ftparchive packages pool >"dists/$suite/main/binary-amd64/Packages"
apt-ftparchive -o APT::FTPArchive::Release::Suite="$suite" \
    -o APT::FTPArchive::Release::Codename="$suite" -o APT::FTPArchive::Release::Origin=Tilanux \
    -o APT::FTPArchive::Release::Components=main -o APT::FTPArchive::Release::Architectures=amd64 \
    release "dists/$suite" >Release
mv Release "dists/$suite/"
GNUPGHOME=$(mktemp -d)
export GNUPGHOME
gpg --batch --passphrase '' --quick-generate-key 'Tilanux disposable Recovery archive' rsa3072 sign 0
gpg --export >/evidence/maintenance.gpg
gpg --batch --clearsign -o "dists/$suite/InRelease" "dists/$suite/Release"
gpgv --keyring /evidence/maintenance.gpg "dists/$suite/InRelease"
cp "dists/$suite/InRelease" /evidence/maintenance.InRelease
cp "dists/$suite/main/binary-amd64/Packages" /evidence/maintenance.Packages
sha256sum pool/*.deb >/evidence/maintenance.sha256
