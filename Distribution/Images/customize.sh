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
    chroot "$root" systemctl disable seatd.service
    chroot "$root" systemctl enable tilanux-dm.service
    for name in org.fcitx.Fcitx5 kbd-layout-viewer5 org.fcitx.fcitx5-migrator; do
      sed -i '/^\[Desktop Entry\]$/a NoDisplay=true' "$root/usr/share/applications/$name.desktop"
    done
    ;;
  recovery)
    chroot "$root" useradd --system --user-group --no-create-home --home-dir /run/tilanux-recovery \
      --shell /usr/sbin/nologin tilanux-recovery
    policy=/usr/lib/tilanux/recovery
    install -d "$root/etc"/{polkit-1/rules.d,systemd/system/seatd.service.d,NetworkManager/conf.d}
    ln -s "$policy/seat.conf" "$root/etc/systemd/system/seatd.service.d/recovery.conf"
    ln -s "$policy/network.conf" "$root/etc/NetworkManager/conf.d/90-recovery.conf"
    ln -s "$policy/10-tilanux-recovery.rules" "$root/etc/polkit-1/rules.d/"
    chroot "$root" systemctl set-default tilanux-recovery.target
    install -Dm755 /src/Images/recovery-boot "$root/etc/initramfs-tools/scripts/tilanux"
    install -Dm755 /src/Images/recovery-hook "$root/etc/initramfs-tools/hooks/tilanux"
    echo RESUME=none >"$root/etc/initramfs-tools/conf.d/resume"
    printf '%s\n' sr_mod isofs uas virtio_scsi >>"$root/etc/initramfs-tools/modules"
    # SquashFS stays read-only. /run is the initramfs tmpfs moved by run-init.
    cat >"$root/etc/fstab" <<'FSTAB'
tmpfs /tmp tmpfs nodev,nosuid,size=128M,mode=1777 0 0
tmpfs /var/tmp tmpfs nodev,nosuid,noexec,size=32M,mode=1777 0 0
tmpfs /var/log tmpfs nodev,nosuid,noexec,size=16M,mode=0755 0 0
tmpfs /var/lib/systemd tmpfs nodev,nosuid,noexec,size=8M,mode=0755 0 0
tmpfs /var/lib/NetworkManager tmpfs nodev,nosuid,noexec,size=8M,mode=0700 0 0
tmpfs /var/lib/udisks2 tmpfs nodev,nosuid,noexec,size=8M,mode=0700 0 0
tmpfs /var/lib/upower tmpfs nodev,nosuid,noexec,size=4M,mode=0755 0 0
FSTAB
    install -d "$root/var/lib"/{systemd,NetworkManager,udisks2,upower} "$root/etc/systemd/journald.conf.d"
    printf '[Journal]\nStorage=volatile\nRuntimeMaxUse=32M\n' >"$root/etc/systemd/journald.conf.d/recovery.conf"
    # No interactive login or implicit maintenance shell.
    chroot "$root" systemctl mask getty@.service serial-getty@.service console-getty.service \
      debug-shell.service rescue.service emergency.service systemd-machine-id-commit.service
    install -Dm644 /src/Debian/debian/tilanux-desktop/debian/tilanux-nouveau-atomic.conf \
      "$root/etc/modprobe.d/tilanux-nouveau-atomic.conf"
    ;;
  *) exit 1 ;;
esac
chroot "$root" systemctl enable NetworkManager.service
chroot "$root" depmod -a "$abi"
chroot "$root" plymouth-set-default-theme tilanux-logo
sed -i '/^ShowDelay=/d; /^\[Daemon\]/a ShowDelay=0' "$root/etc/plymouth/plymouthd.conf"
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
