#!/bin/sh
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

# The VM harness's commands inside an installed guest. boot.py puts this
# file on a read-only harness disk; the test account runs it with sudo from
# its desktop Terminal. Output goes only to the guest's first serial port,
# which QEMU writes to a file on the host, framed so that boot.py can read
# each command's output and exit status:
#
#   TLX BEGIN <label>
#   TLX SECTION <name>
#   <output>
#   TLX STATUS <name> <exit status>
#   TLX END <label>
#
#   guest.sh evidence LABEL   record the system's state
#   guest.sh break PACKAGE    install the deliberately broken test package
#                             with APT, so that the recovery hook runs
#   guest.sh restore NAME     restore the Timeshift snapshot NAME
set -u

exec >/dev/ttyS0 2>&1
stty -F /dev/ttyS0 115200

account=${SUDO_USER:?run with sudo from the test account}

section() {
    name=$1
    shift
    echo "TLX SECTION $name"
    "$@"
    echo "TLX STATUS $name $?"
}

case ${1:-} in
evidence)
    label=$2
    echo "TLX BEGIN $label"
    section mounts findmnt -rn -o TARGET,SOURCE,FSTYPE,OPTIONS
    section fstab cat /etc/fstab
    section subvolumes btrfs subvolume list /
    section kernel uname -r
    section cmdline cat /proc/cmdline
    section packages dpkg-query -W -f '${db:Status-Abbrev}\t${Package}\t${Version}\n'
    section audit dpkg --audit
    # Exit status 0: no setup state; the listing shows the directory.
    section setup-state sh -c 'ls -ln /var/lib/tilanux; test ! -e /var/lib/tilanux/setup-pending'
    section account id "$account"
    section hostname hostnamectl hostname
    section timezone timedatectl show -p Timezone --value
    section locale localectl status
    # The files the system locale and keyboard persist in, the links Debian
    # keeps to them, and what locale1 reports from them.
    section locale-conf cat /etc/locale.conf
    section keyboard-file cat /etc/default/keyboard
    section locale-links readlink /etc/default/locale /etc/vconsole.conf
    section locale1 busctl get-property org.freedesktop.locale1 /org/freedesktop/locale1 \
        org.freedesktop.locale1 Locale X11Layout X11Variant
    section recovery tilanux-recovery status
    section snapshot-menu grep -E '^[[:space:]]*(submenu|menuentry) ' /boot/grub/grub-btrfs.cfg
    section personal-file cat "/home/$account/after-snapshot.txt"
    section display-manager journalctl -b -u tilanux-dm -o cat --no-pager
    echo "TLX END $label"
    ;;
break)
    echo "TLX BEGIN break"
    section install apt-get install -y "$2"
    section recovery tilanux-recovery status
    echo "TLX END break"
    ;;
restore)
    echo "TLX BEGIN restore"
    section restore tilanux-recovery restore "$2"
    echo "TLX END restore"
    ;;
*)
    echo "TLX usage: guest.sh evidence LABEL | break PACKAGE | restore SNAPSHOT"
    exit 2
    ;;
esac
