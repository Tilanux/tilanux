#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
source /src/Images/snapshot.sh
apt-get install -yqq --no-install-recommends build-essential ca-certificates curl devscripts \
  equivs debian-keyring gpgv libsodium-dev libsystemd-shared
mkdir /out/source
cp /src/Images/{ostree/build.sh,snapshot.sh} /out/source/
cd /out/source
pool=https://deb.debian.org/debian/pool/main
for file in composefs_1.0.8{.orig.tar.gz,-3.dsc,-3.debian.tar.xz} ostree_2025.2{.orig.tar.xz,-1.dsc,-1.debian.tar.xz}; do
  curl --max-time 120 --retry 2 -fsSLO "$pool/${file:0:1}/${file%%_*}/$file"
done
sha256sum -c <<'HASHES'
661933d95788f8d23772c1006a0904a1c6c430540ce3ddd6a5d5ae52382cef9f  composefs_1.0.8-3.dsc
bd5255dde2c7e1c3ff0c194b4440c804d9430e0645ca1dedafe5dfb3c93b8ffb  ostree_2025.2-1.dsc
2b2b11f9a25744c82e9e12b098eefd0ab42d56ae6322634c15f966b3a64926ef  composefs_1.0.8.orig.tar.gz
01af30b60aa947d673d7ea6eeb3fc679be3737de093a43cb4564933a7e0537f7  composefs_1.0.8-3.debian.tar.xz
f244a408c909998a778e127fcc22c1b502b4d013f15f26948f47cc72ffe2eef4  ostree_2025.2.orig.tar.xz
0c38a7cbbe75a8b7871ab5ee17c21715815794e04fceb592dd1404ca4c740ea1  ostree_2025.2-1.debian.tar.xz
HASHES
useradd -m builder
cd /work
for source in composefs ostree; do
  gpgv --keyring /usr/share/keyrings/debian-keyring.gpg /out/source/"$source"*.dsc
  dpkg-source -x /out/source/"$source"*.dsc "$source"
  if [[ $source == ostree ]]; then
    # Keep Debian's Flatpak ABI, network and verification backends.
    sed -i '/--with-.*grub/d; /--with-dracut/d; s/--without-composefs/--with-composefs --with-ed25519-libsodium/' ostree/debian/rules
    sed -i '/grub\|dracut/d' ostree/debian/ostree-boot.install
    printf '%s\n' etc/grub.d/15_ostree usr/libexec/libostree/grub2-15_ostree >ostree/debian/not-installed
    unlink ostree/debian/ostree-boot.README.Debian
    sed -i '/^ libmount-dev,/a\ libcomposefs-dev,\n libsodium-dev,
      /^Package: ostree-boot$/,/^Package: ostree-tests$/ {
        /^Recommends:/,/^Description:/c\Description: OSTree verified root helpers for Tilanux
        /^ libostree provides/,/^$/c\ Includes systemd integration and prepare-root.\n
      }' ostree/debian/control
    (cd ostree && DEBEMAIL='Asaad Khan <developer.asaad@gmail.com>' dch -v 2025.2-1+tilanux1 \
      'Enable composefs and Ed25519. Exclude GRUB and dracut integration.')
  fi
  mk-build-deps -B -i -r -t 'apt-get -y --no-install-recommends' "$source/debian/control"
  chown -R builder:builder /work
  (cd "$source" && runuser -u builder -- dpkg-buildpackage -B -us -uc)
  if [[ $source == composefs ]]; then
    apt-get install -y ./libcomposefs1_*deb ./libcomposefs-dev_*deb ./composefs_*deb
  fi
done
cp libcomposefs1_*.deb libostree-1-1_*.deb ostree_*.deb ostree-boot_*.deb /out/
cp *.buildinfo /out/source/
apt-get install -y --no-install-recommends /out/*.deb flatpak
ostree --version | tee /out/features
for feature in composefs sign-ed25519 ex-fsverity gpgme; do grep -w "$feature" /out/features; done
flatpak --version
ldd /usr/lib/ostree/ostree-prepare-root
dpkg-query -W -f='${binary:Package}\t${Version}\t${source:Package}\t${source:Version}\n' >/out/builder
