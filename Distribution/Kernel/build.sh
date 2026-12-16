#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
source /src/Images/snapshot.sh
version=6.12.121-1
abi=6.12.121-tilanux1-amd64
export KBUILD_BUILD_USER=tilanux KBUILD_BUILD_HOST=builder KBUILD_BUILD_VERSION=1
export DISTRIBUTION_OFFICIAL_BUILD=1 DISTRIBUTOR=Tilanux DISTRIBUTION_VERSION=$version+tilanux1
apt-get install -yqq --no-install-recommends build-essential bc bison flex libelf-dev libssl-dev   libdw-dev pahole kmod rsync cpio openssl python3 xz-utils zstd libncurses-dev gnupg gpgv debian-keyring
dpkg-query -W -f='${binary:Package}\t${Version}\t${source:Package}\t${source:Version}\n' >/out/builder
install -d -o _apt /out/source
cd /out/source
apt-get source --download-only linux="$version"
sha256sum -c <<'HASHES'
f797eb2d85d439f91bb4a9b581a66194f1f562448f0f868fe47ec956d05fead3  linux_6.12.121-1.dsc
62da24bb5ea2645455afe626a41c9ad939ef615814d2a619a626d980f55424dd  linux_6.12.121.orig.tar.xz
4b4d643a56b6e2600f69920e0ae9d35f687eb2736f77497280b4cd2e8ab26b81  linux_6.12.121-1.debian.tar.xz
HASHES
gpgv --keyring /usr/share/keyrings/debian-keyring.gpg linux_*.dsc
dpkg-source -x linux_*.dsc /work/linux
cp -r /src/Kernel /src/Images/snapshot.sh .
cd /work
install -d -o _apt download
cd download
apt-get download linux-image-6.12.121+deb13-amd64="$version"
sha256sum *.deb >/out/reference
dpkg-deb -x *.deb /work/reference
cd /work
cp reference/boot/config-* /out/source/base.config
echo 'd96e674f79ad41f80ecd0762287998757c49ade31643037262913f5fc4912083  /out/source/base.config' | sha256sum -c -
cd linux
export SOURCE_DATE_EPOCH=$(dpkg-parsechangelog -STimestamp)
export KBUILD_BUILD_TIMESTAMP=$(date -u -d "@$SOURCE_DATE_EPOCH")
while read -r patch; do
  [[ -z $patch || $patch == '#'* ]] || patch --batch --fuzz=0 -p1 <"/src/Kernel/$patch"
done </src/Kernel/series
scripts/kconfig/merge_config.sh -m /out/source/base.config /src/Kernel/amd64.config
make olddefconfig
cp .config /out/source/final.config
scripts/diffconfig /out/source/base.config .config | tee /out/config.diff
for symbol in EFI_STUB FS_VERITY CRYPTO_SHA256 MODULE_SIG_FORCE MODULE_SIG_ALL MICROCODE MODVERSIONS \
    BLK_DEV_NVME SATA_AHCI VIRTIO_BLK USB_STORAGE USB_XHCI_HCD DM_CRYPT EXT4_FS EROFS_FS OVERLAY_FS \
    DRM_AMDGPU DRM_NOUVEAU DRM_I915 DRM_XE DRM_VIRTIO_GPU DMA_SHARED_BUFFER SND_HDA_INTEL SND_SOC_SOF \
    IWLWIFI BT_HCIBTUSB HID_MULTITOUCH SUSPEND ZRAM NAMESPACES SECURITY_APPARMOR KVM; do
  grep -Ex "CONFIG_$symbol=[ym]" .config
done
test "$(make -s kernelrelease)" = "$abi"
df -h .
make -j"$(nproc)" bzImage modules > /work/build.log || { tail -50 /work/build.log; exit 1; }
make -s -j"$(nproc)" modules_install INSTALL_MOD_PATH=/work/image/usr INSTALL_MOD_STRIP=1
modules=/work/image/usr/lib/modules/$abi
unlink "$modules/build"
install -Dm644 arch/x86/boot/bzImage "/work/image/boot/vmlinuz-$abi"
cp .config "/work/image/boot/config-$abi"
cp certs/signing_key.x509 /out/
headers=/work/headers/usr/src/linux-headers-$abi
srctree=. SRCARCH=x86 CC=gcc HOSTCC=gcc scripts/package/install-extmod-build "$headers"
cp .config "$headers/"
mkdir -p "/work/headers/usr/lib/modules/$abi"
ln -s "/usr/src/linux-headers-$abi" "/work/headers/usr/lib/modules/$abi/build"
for kind in image headers; do
  name=tilanux-linux-$kind-$abi
  dest=/work/$kind
  install -Dm644 debian/copyright "$dest/usr/share/doc/$name/copyright"
  mkdir "$dest/DEBIAN"
  cat >"$dest/DEBIAN/control" <<CONTROL
Package: $name
Source: tilanux-linux
Version: $DISTRIBUTION_VERSION
Architecture: amd64
Section: kernel
Priority: optional
Maintainer: Asaad Khan <developer.asaad@gmail.com>
Description: Tilanux Linux $kind for $abi
CONTROL
  if [[ $kind == image ]]; then
    echo 'Depends: kmod, initramfs-tools' >>"$dest/DEBIAN/control"
    echo 'Conflicts: linux-image-amd64, dkms' >>"$dest/DEBIAN/control"
  else
    echo 'Depends: gcc-14, make, libelf1t64, libssl3t64' >>"$dest/DEBIAN/control"
  fi
  dpkg-deb --root-owner-group -Zxz -z3 --build "$dest" /out/
done
df -h .
