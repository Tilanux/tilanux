#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir -m700 keys
mkdir transport
python3 - <<'PY'
from base64 import b64encode
from nacl.bindings import crypto_sign_keypair
from pathlib import Path

public, secret = crypto_sign_keypair()
Path('keys/commit').write_bytes(b64encode(secret) + b'\n')
Path('public').write_bytes(b64encode(public) + b'\n')
PY
for role in boot release tls; do
  openssl req -x509 -newkey rsa:2048 -noenc -days 2 -subj "/CN=G0 $role" \
    -addext 'subjectAltName=IP:10.0.2.2' -out "$role.pem" -keyout "keys/$role" 2>keys/generation
done
openssl x509 -in release.pem -pubkey -noout > release.pub
guid=$(cat /proc/sys/kernel/random/uuid)
virt-fw-vars -i /usr/share/OVMF/OVMF_VARS_4M.fd -o secure.fd --secure-boot \
  --set-pk "$guid" boot.pem --add-kek "$guid" boot.pem --add-db "$guid" boot.pem
efi=/usr/lib/systemd/boot/efi
sbsign --key keys/boot --cert boot.pem --output transport/BOOTX64.EFI "$efi/systemd-bootx64.efi"
sbverify --cert boot.pem transport/BOOTX64.EFI

# The fixture needs only the commands used in the headless tests.
mkdir -p base/{dev,proc,run,sys,sysroot,tmp,var,boot,usr/{etc,bin,lib/ostree,share}}
ln -s usr/bin base/bin
ln -s usr/bin base/sbin
ln -s usr/lib base/lib
ln -s sysroot/ostree base/ostree
ln -s var/home base/home
ln -s var/Applications base/Applications
cp /bin/busybox base/usr/bin
for applet in $(busybox --list); do [[ $applet == busybox ]] || ln -s busybox "base/usr/bin/$applet"; done
copy_tools() {
  local root=$1 tool lib
  shift
  for tool; do
    install -m755 "$tool" "$root/usr/bin/${tool##*/}"
  done
  ldd "$@" | awk '$2=="=>" && $3 ~ /^\// {print $3} $2 ~ /^\(/ && $1 ~ /^\// {print $1}' | sort -u > libraries
  while read -r lib; do
    case "$lib" in
      /lib64/*) install -D "$lib" "$root$lib" ;;
      *) install -D "$lib" "$root/usr/lib/x86_64-linux-gnu/${lib##*/}" ;;
    esac
  done < libraries
}
g++ -std=c++20 -Wall -Wextra -Wconversion -Werror -O2 /test/Select.cpp -lblkid -o Select
copy_tools base kernel/usr/lib/systemd/systemd-bless-boot ./Select /usr/local/bin/ostree /usr/bin/{kmod,curl,openssl,findmnt,fsverity,setfacl,getfacl,dpkg-query} "$(command -v blkid)" /usr/local/lib/ostree/ostree-prepare-root
ln -sfn kmod base/usr/bin/modprobe
ln -sfn kmod base/usr/bin/modinfo
cp /test/transaction base/usr/lib/
cp public base/usr/lib/ostree/commit.pub
cp release.pub tls.pem base/usr/lib/
printf '[composefs]\nenabled=signed\nkeypath=/public\n' > base/usr/lib/ostree/prepare-root.conf
printf 'ID=tilanux\nPRETTY_NAME="Tilanux G0"\n' > base/usr/lib/os-release
ln -s ../usr/lib/os-release base/usr/etc/os-release
echo 'root:x:0:0:root:/root:/bin/sh' > base/usr/etc/passwd
echo 'root:x:0:' > base/usr/etc/group
echo base > base/usr/etc/local
ln -s /var/lib/accounts/shadow base/usr/etc/shadow
echo 'hosts: files dns' > base/usr/etc/nsswitch.conf
if [[ ! -e kernel/lib ]]; then ln -s usr/lib kernel/lib; fi
ostree --repo=repo init --mode=bare
for id in A B; do
  case "$id" in
    A) kernel=6.12.117+deb13-amd64 ;;
    B) kernel=6.12.121+deb13-amd64 ;;
  esac
  cp -a base "$id"
  mod=usr/lib/modules/$kernel
  depmod -b kernel "$kernel"
  for driver in efivarfs i6300esb virtio_pci virtio_blk virtio_net ext4 vfat nls_cp437 nls_ascii nls_utf8 nls_iso8859-1 loop erofs overlay; do
    modprobe -d "$PWD/kernel" -S "$kernel" --show-depends "$driver" > deps
    while read -r op path rest; do
      if [[ $op == insmod ]]; then
        install -D "$path" "$id/$mod/${path#*/modules/$kernel/}"
      fi
    done < deps
  done
  cp kernel/"$mod"/modules.{builtin,builtin.modinfo,order} "$id/$mod/"
  depmod -b "$id" "$kernel"
  cp "kernel/boot/vmlinuz-$kernel" "$id/$mod/vmlinuz"
  dd if=/dev/urandom of="$id/usr/share/probe" bs=4096 count=8 status=none
  echo "$id" > "$id/usr/lib/release"
  echo "$id" > "$id/usr/etc/defaults"
  mkdir -p "$id/usr/share/dpkg"
  dpkg-deb -f inputs/linux-image-"$kernel"_*.deb | sed '/^Package:/a Status: install ok installed' > "$id/usr/share/dpkg/status"
  (cd "$id" && find "$mod" -type f | sort | xargs sha256sum > usr/lib/modules.sha256)
  cp "$id/usr/lib/modules.sha256" "/evidence/$id.modules"
  ostree --repo=repo commit -b "$id" -s "$GITHUB_SHA $id" --generate-composefs-metadata \
    --add-metadata-string="version=$id" --tree="dir=$id"
  ostree --repo=repo sign --sign-type=ed25519 --keys-file=keys/commit "$id"
  ostree --repo=repo sign --verify --keys-file=public "$id"
  ostree --repo=repo rev-parse "$id" > "$id.commit"
  ostree --repo=repo show "$id" | tee "/evidence/$id.commit"
done
# The independent encoders only read the immutable source repository.
for id in A B; do
  ostree --repo=repo static-delta generate --empty --to="$id" --inline \
    --min-fallback-size=0 --filename="$PWD/transport/$id.full" &
  jobs+=("$!")
done
ostree --repo=repo static-delta generate --from=A --to=B --inline \
  --min-fallback-size=0 --filename="$PWD/transport/AB.delta"
for job in "${jobs[@]}"; do wait "$job"; done
ostree --repo=repo fsck
for route in full incremental; do
  ostree --repo="$route" init --mode=bare
  if [[ $route == incremental ]]; then files=(A.full AB.delta); else files=(B.full); fi
  for file in "${files[@]}"; do
    ostree --repo="$route" static-delta apply-offline "$PWD/transport/$file"
  done
  ostree --repo="$route" fsck
  ostree --repo="$route" sign --verify --keys-file=public "$(cat B.commit)"
done
stat -c '%s %n' transport/* | tee /evidence/transfers
