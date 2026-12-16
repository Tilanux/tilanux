#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
source /src/Images/snapshot.sh
apt-get install -yqq --no-install-recommends /tree/*.deb g++ cmake ninja-build libblkid-dev libfdisk-dev libpam0g-dev libsystemd-dev libcurl4-openssl-dev \
  libssl-dev libjson-c-dev systemd-ukify systemd-boot-tools systemd-boot-efi python3-nacl python3-virt-firmware \
  python3-pexpect python3-jsonschema python3-pil sbsigntool openssl ovmf qemu-system-x86 qemu-utils \
  mtools dosfstools fdisk e2fsprogs cpio zstd erofs-utils acl attr kmod initramfs-tools-core
apt-get download systemd-boot=257.13-1~deb13u1
dpkg-deb -x systemd-boot_*.deb /manager
ostree --version
# The peer radio runs only in disposable test guests.
apt-get download hostapd strace
dpkg-deb -x strace_*.deb /diagnostic
dpkg-deb -x hostapd_*.deb /radio
dpkg-deb -f hostapd_*.deb Version Depends
