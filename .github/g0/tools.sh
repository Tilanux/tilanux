#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive LC_ALL=C
echo "$GITHUB_SHA" > /evidence/revision
sed -i 's/^Components: main$/Components: main non-free-firmware/' /etc/apt/sources.list.d/debian.sources
apt-get update -qq --error-on=any
apt-get install -yqq --no-install-recommends ca-certificates curl xz-utils meson ninja-build \
  bison build-essential pkg-config libglib2.0-dev liblzma-dev zlib1g-dev libext2fs-dev libmount-dev \
  libsodium-dev libssl-dev libattr1-dev libblkid-dev libcap-dev libsystemd-dev \
  libsystemd-shared ostree=2025.2-1 systemd-ukify=257.13-1~deb13u1 systemd-boot-efi=257.13-1~deb13u1 \
  python3-nacl python3-virt-firmware python3-pexpect sbsigntool openssl busybox-static kmod \
  ovmf qemu-system-x86 mtools dosfstools fdisk e2fsprogs cpio fsverity acl cryptsetup-bin
dpkg-query -W -f='${binary:Package}\t${Version}\t${source:Package}\t${source:Version}\n' > /evidence/packages
apt-cache policy shim-signed | tee /evidence/shim
ostree --version | tee /evidence/stock
/usr/lib/systemd/ukify --version
ls /usr/share/OVMF /usr/lib/systemd/boot/efi
install -d -o _apt inputs
(
  cd inputs
  apt-get download systemd-boot=257.13-1~deb13u1 linux-image-6.12.117+deb13-amd64=6.12.117-1 \
    linux-image-6.12.121+deb13-amd64=6.12.121-1 amd64-microcode=3.20250311.1
  sha256sum *.deb > /evidence/inputs
  for deb in *.deb; do dpkg-deb -x "$deb" /work/kernel; done
)
sha256sum -c <<'LOCK'
0a43cbe83ed5992d309a3a116bcc808d0a44c1e822e828f92164c2584d8e3a95  /evidence/packages
b6fec36fd6cb51e978daa6f2f29bb5b5b72aa7a8bc4f5ff23616205a174c42be  /evidence/inputs
LOCK
for config in kernel/boot/config-*; do
  cp "$config" /evidence/
  grep -E '^CONFIG_(EFI_STUB|FS_VERITY|EROFS_FS|OVERLAY_FS|EXT4_FS|VIRTIO_BLK|CRYPTO_SHA256|MICROCODE)=' "$config"
done

# Debian's 2025.2-1 explicitly configures --without-composefs. Use its
# unmodified upstream tarball and the verified Debian composefs source.
curl -fsSLO https://deb.debian.org/debian/pool/main/o/ostree/ostree_2025.2.orig.tar.xz
curl -fsSLO https://deb.debian.org/debian/pool/main/c/composefs/composefs_1.0.8.orig.tar.gz
sha256sum -c <<'HASHES'
f244a408c909998a778e127fcc22c1b502b4d013f15f26948f47cc72ffe2eef4  ostree_2025.2.orig.tar.xz
2b2b11f9a25744c82e9e12b098eefd0ab42d56ae6322634c15f966b3a64926ef  composefs_1.0.8.orig.tar.gz
HASHES
tar xf composefs_1.0.8.orig.tar.gz
meson setup build composefs-1.0.8 --prefix=/usr/local --libdir=lib -Dman=disabled -Dfuse=disabled
ninja -C build install
tar xf ostree_2025.2.orig.tar.xz
(
  cd libostree-2025.2
  ./configure --prefix=/usr/local --libdir=/usr/local/lib --disable-man --disable-gtk-doc \
    --disable-rofiles-fuse --disable-introspection --without-soup --without-gpgme --without-selinux \
    --with-composefs --with-ed25519-libsodium --with-libmount --with-libsystemd
  make -j4
  make install
)
ldconfig
ostree --version | tee /evidence/engine
for feature in composefs sign-ed25519 ex-fsverity; do grep -w "$feature" /evidence/engine; done
find /usr/local -name ostree-prepare-root
df -h .
bash /test/compose.sh
bash /test/media.sh
python3 -u /test/validate.py
