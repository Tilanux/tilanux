#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Candidate construction runs with a separate, ephemeral signing identity.
set -euo pipefail
source_dir=$(realpath "$(dirname "$0")")
output=$(realpath -m "$1")
certificate=$(realpath "$2")
key=$(realpath "$3")
mkdir "$output" "$output/source" "$output/notices"
cd "$output/source"
# Debian trixie systemd 257.13-1~deb13u1, no Debian EFI source changes.
url=https://deb.debian.org/debian/pool/main/s/systemd
for f in systemd_257.13-1~deb13u1.{dsc,debian.tar.xz} systemd_257.13.orig.tar.gz; do
    curl -fsSLO --retry 3 "$url/$f"
done
apt-get download shim-signed=1.51~1+deb13u1+16.1-2~deb13u1 \
    shim-helpers-amd64-signed=1+16.1+2~deb13u1 shim-unsigned=16.1-2~deb13u1
sha256sum -c "$source_dir/debian.sha256"
work=$(mktemp -d)
for package in shim-signed shim-helpers-amd64-signed shim-unsigned; do
    dpkg-deb -x "$package"_*.deb "$work"
    cp "$work/usr/share/doc/$package/copyright" "../notices/$package"
done
cp "$work/usr/lib/shim/shimx64.efi.signed" ../shimx64.efi
cp "$work/usr/lib/shim/mmx64.efi.signed" ../mmx64.efi
sbverify --list ../shimx64.efi | grep 'Microsoft UEFI CA'
openssl x509 -inform DER -in "$work/usr/share/shim/debian-uefi-ca.der" -out ../debian.pem
sbverify --cert ../debian.pem ../mmx64.efi
tar -xf systemd_257.13.orig.tar.gz -C "$work"
tar -xf systemd_257.13-1~deb13u1.debian.tar.xz -C "$work/systemd-257.13"
cd "$work/systemd-257.13"
cp debian/copyright "$output/notices/systemd"
cp LICENSE.LGPL2.1 "$output/notices/"
test ! -e debian/patches/series
patch -p1 --fuzz=0 <"$source_dir/firmware.patch"
sha256sum src/boot/boot.c >"$output/notices/patched.sha256"
meson setup build --buildtype=release -Dmode=release -Dauto_features=disabled -Dbootloader=enabled -Dtests=false \
    -Dsbat-distro=tilanux -Dsbat-distro-summary=Tilanux -Dsbat-distro-url=https://github.com/Tilanux/tilanux \
    -Dsbat-distro-pkgname=tilanux-bootloader -Dsbat-distro-version=257.13-1
ninja -C build src/boot/systemd-bootx64.efi
cd "$output"
openssl x509 -in "$certificate" -outform DER -out tilanux.der
sbsign --key "$key" --cert "$certificate" --output systemd-bootx64.efi "$work/systemd-257.13/build/src/boot/systemd-bootx64.efi"
sbverify --cert "$certificate" systemd-bootx64.efi
objdump -s -j .sbat systemd-bootx64.efi
sha256sum *.efi tilanux.der debian.pem >SHA256SUMS
