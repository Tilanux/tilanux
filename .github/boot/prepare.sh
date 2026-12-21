#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
source /src/Images/snapshot.sh
apt-get install -yqq --no-install-recommends g++ cmake ninja-build libblkid-dev libfdisk-dev libefiboot-dev libefivar-dev nlohmann-json3-dev libssl-dev libarchive-dev libsystemd-dev libcurl4-openssl-dev \
  jq apt-utils gnupg systemd-boot-tools python3-virt-firmware python3-jsonschema gpgv openssl ovmf qemu-system-x86 \
  mtools dosfstools fdisk e2fsprogs zstd acl attr libcap2-bin kmod cpio xorriso squashfs-tools tesseract-ocr tesseract-ocr-eng python3-pil python3-pexpect
mkdir /packages
cd /packages
apt-get download hello v4l2loopback-dkms acl attr
sha256sum -- *.deb > SHA256SUMS
# The isolated access point is never packaged into Recovery.
mkdir /radio
cd /radio
apt-get download hostapd
dpkg-deb -x hostapd_*.deb /radio
dpkg-deb -f hostapd_*.deb Version Depends
mkdir /kernels
cd /kernels
apt-get download linux-image-6.12.117+deb13-amd64=6.12.117-1
sha256sum *.deb >SHA256SUMS
