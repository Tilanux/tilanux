#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
# Invoked before mmdebstrap tears down the transient chroot mounts.
set -euo pipefail
root=$1
abi=$(cat /work/abi)
role=$(basename "$root")
case "$role" in
  installed)
    chroot "$root" systemctl enable tilanux-dm.service
    for name in org.fcitx.Fcitx5 kbd-layout-viewer5 org.fcitx.fcitx5-migrator; do
      sed -i '/^\[Desktop Entry\]$/a NoDisplay=true' "$root/usr/share/applications/$name.desktop"
    done
    ;;
  recovery)
    chroot "$root" useradd --system --user-group --no-create-home --home-dir /run/tilanux-recovery \
      --shell /usr/sbin/nologin tilanux-recovery
    # No interactive login or implicit maintenance shell.
    chroot "$root" systemctl mask getty@.service serial-getty@.service console-getty.service \
      debug-shell.service rescue.service emergency.service
    install -Dm644 /src/Debian/debian/tilanux-desktop/debian/tilanux-nouveau-atomic.conf \
      "$root/etc/modprobe.d/tilanux-nouveau-atomic.conf"
    ;;
  *) exit 1 ;;
esac
chroot "$root" systemctl enable NetworkManager.service
chroot "$root" depmod -a "$abi"
chroot "$root" plymouth-set-default-theme tilanux-logo
cat >>"$root/etc/initramfs-tools/modules" <<'MODULES'
virtio_blk
virtio_gpu
nvme
ahci
xhci_pci
usb_storage
usbhid
dm_crypt
ext4
squashfs
loop
efivarfs
vfat
i915
xe
amdgpu
nouveau
MODULES
echo AMD64UCODE_INITRAMFS=early >>"$root/etc/default/amd64-microcode"
printf 'IUCODE_TOOL_INITRAMFS=early\nIUCODE_TOOL_SCANCPUS=no\n' >>"$root/etc/default/intel-microcode"
# The construction chroot has no target device for Debian's fsck hook
# to probe. Subsequent installed updates use the actual root in fstab.
if [[ $role == installed ]]; then
  config=$root/etc/initramfs-tools/conf.d/tilanux-build
  test ! -e "$config"
  echo FSTYPE=ext4 >"$config"
fi
chroot "$root" update-initramfs -u -k "$abi"
if [[ $role == installed ]]; then
  unlink "$config"
fi
chroot "$root" lsinitramfs "/boot/initrd.img-$abi" >"/out/$role.initrd"
chroot "$root" dpkg --triggers-only -a
chroot "$root" dpkg --audit >"/out/$role.audit"
test ! -s "/out/$role.audit"
chroot "$root" fc-cache -f
chroot "$root" update-mime-database /usr/share/mime
chroot "$root" ldconfig
