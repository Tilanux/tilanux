#!/usr/bin/env bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail

# Add serial observation and the test client only to a throwaway optical copy.
# The squashfs, installer, boot executables and package pool stay unchanged.
xorriso -osirrox on -indev baseline.iso -extract /boot/grub/grub.cfg grub.cfg
sed -i -E '/^[[:space:]]*linux[[:space:]]/s/ quiet / console=ttyS0,115200 /' grub.cfg
grep 'console=ttyS0' grub.cfg
xorriso -indev baseline.iso -outdev observed.iso -map grub.cfg /boot/grub/grub.cfg \
  -map .github/legacy/install.py /fixture.py -boot_image any replay
cp /usr/share/OVMF/OVMF_VARS_4M.fd vars.fd
truncate -s 24G target.raw
/usr/bin/python3 - <<'PY'
import pexpect
import sys

with pexpect.spawn('qemu-system-x86_64', [
    '-machine', 'q35,accel=kvm:tcg', '-m', '4096', '-smp', '2',
    '-display', 'none', '-serial', 'stdio', '-nic', 'none', '-no-reboot',
    '-drive', 'if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd',
    '-drive', 'if=pflash,format=raw,file=vars.fd', '-boot', 'd', '-cdrom', 'observed.iso',
    '-drive', 'if=none,id=target,file=target.raw,format=raw',
    '-device', 'virtio-blk-pci,drive=target,serial=TilanuxFixture',
], timeout=450, encoding='utf-8', codec_errors='replace', echo=False) as guest:
    guest.logfile_read = sys.stdout
    guest.expect('login: ')
    guest.sendline('tilanux')
    guest.expect('[Pp]assword:')
    guest.sendline('live')
    guest.expect(r':~\$ ')
    guest.sendline('sudo -n python3 -u /run/live/medium/fixture.py')
    guest.expect(['Fixture installed', 'Traceback', 'Fixture refused'], timeout=1500)
    if guest.after != 'Fixture installed':
        guest.expect(r':~\$ ')
        sys.exit('Legacy installer failed')
    guest.expect(r':~\$ ')
    guest.sendline('sudo -n systemctl poweroff')
    guest.expect(pexpect.EOF, timeout=180)
PY

# Inspect the closed disk as an ordinary file. Never attach host block devices.
sfdisk --json target.raw | tee evidence/layout.json
jq -e '.partitiontable | .label == "gpt" and .sectorsize == 512 and
  (.partitions | length == 2 and .[0].size == 1048576)' evidence/layout.json
esp=$(jq '.partitiontable.partitions[0].start * 512' evidence/layout.json)
mdir -i "target.raw@@$esp" ::/EFI/debian ::/EFI/BOOT | tee evidence/efi.txt
grep -qi grubx64 evidence/efi.txt
start=$(jq '.partitiontable.partitions[1].start' evidence/layout.json)
dd if=target.raw of=root.ext4 bs=4M iflag=skip_bytes skip=$((start * 512)) conv=sparse status=none
debugfs -R 'dump /var/lib/dpkg/status status' root.ext4
debugfs -R 'cat /etc/fstab' root.ext4 | tee evidence/fstab
grep -q /boot/efi evidence/fstab
debugfs -R 'cat /etc/passwd' root.ext4 | grep '^fixture:.*:/home/fixture:'
debugfs -R 'cat /etc/apt/sources.list.d/tilanux.sources' root.ext4 | grep -F 'https://tilanux.github.io/apt'
debugfs -R 'cat /boot/grub/grub.cfg' root.ext4 | grep 'vmlinuz-6.12.121+deb13-amd64'
debugfs -R 'cat /usr/lib/os-release' root.ext4 | tee evidence/os-release
grep -F 'Tilanux 0.1.1' evidence/os-release
dpkg-query --admindir="$PWD" -W -f='${db:Status-Abbrev}\t${Package}\t${Version}\n' |
  awk -F '\t' '$1 == "ii " {print $2 "\t" $3}' | LC_ALL=C sort > evidence/installed.packages
LC_ALL=C comm -3 evidence/{live,installed}.packages
grep -q '^grub-efi-amd64[[:space:]]' evidence/installed.packages
grep -q '^packagekit[[:space:]]' evidence/installed.packages
if grep -E '^(live-(boot|config|tools)|tilanux-installer)' evidence/installed.packages; then exit 1; fi
grep -E '^(tilanux-|xdg-desktop-portal-tilanux)' evidence/live.packages | grep -v '^tilanux-installer' > expected
grep -E '^(tilanux-|xdg-desktop-portal-tilanux)' evidence/installed.packages | diff -u expected -
wc -l evidence/*.packages
sha256sum evidence/*.packages
echo 'ac25e08eb1edff223ad6ac81fff3a426dc7e2d12cd607bb9b760fa31860d4879  evidence/installed.packages' | sha256sum -c -

# Keep a searchable cross-reference for migration without uploading a disk,
# account database, key material, or any user files.
dpkg-query --admindir="$PWD" -W -f='${db:Status-Abbrev}\t${binary:Package}\t${source:Package}\t${source:Version}\t${Pre-Depends}\t${Depends}\t${Recommends}\n' |
  awk -F '\t' '$1 == "ii "' > evidence/dependencies.tsv
mkdir metadata
for tree in /var/lib/dpkg/info /usr/lib/systemd/system /usr/lib/systemd/user /usr/lib/tmpfiles.d /usr/lib/sysusers.d; do
  debugfs -R "rdump $tree metadata" root.ext4
  test -d "metadata/${tree##*/}"
done
(
  cd metadata
  export LC_ALL=C
  grep -HE '^/(etc|var|home|run|Applications|Volumes|usr/local|usr/lib/(systemd|sysusers.d|tmpfiles.d))(/|$)' info/*.list > ../evidence/owners.txt
  grep -HEv '^[[:space:]]*(#|$)' info/*.triggers > ../evidence/triggers.txt
  scripts=(info/*.{preinst,postinst,prerm,postrm})
  sha256sum "${scripts[@]}" > ../evidence/scripts.sha256
  grep -HnE '/(etc|var|usr|boot|run|home|Applications|Volumes)\b|update-|adduser|systemctl|dpkg-(trigger|divert)|ldconfig' \
    "${scripts[@]}" > ../evidence/script-references.txt
  find system user sysusers.d tmpfiles.d -type f -print0 | sort -z |
    xargs -0 grep -HE '^(User|Group|Exec(Start|Stop)[^=]*|[A-Za-z]+Directory|ReadWritePaths|ProtectSystem|WantedBy|After|Requires)=|^[a-zA-Z]+[+!-]*[[:space:]]+/' > ../evidence/services.txt
  if grep -Eh '/(AGENTS|prompt|TASKS|Tilanux-Boot-Installation-Recovery-Update-Architecture)\.md$' info/*.list; then
    exit 1
  fi
)
wc -l evidence/*
