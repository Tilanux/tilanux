#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir -p early/kernel/x86/microcode
cat kernel/usr/lib/firmware/amd-ucode/microcode_amd*.bin > early/kernel/x86/microcode/AuthenticAMD.bin
(cd early && find . | cpio -o -H newc) > ucode.img
for id in A B R; do
  case "$id" in
    A) kernel=6.12.117+deb13-amd64 ;;
    B|R) kernel=6.12.121+deb13-amd64 ;;
  esac
  root=init-$id
  cp -a base "$root"
  mv "$root/usr/etc" "$root/etc"
  cp -a "${id/R/B}/usr/lib/modules" "$root/usr/lib"
  rm "$root/usr/lib/modules/$kernel/vmlinuz"
  cp public "$root/"
  install -m755 /test/init "$root/init"
  cp /test/transaction "$root/"
  mkdir "$root/etc/ostree"
  cmd="console=ttyS0,115200 panic=2 quiet tilanux=$id"
  if [[ $id != R ]]; then
    commit=$(cat "$id.commit")
    cmd+=" ostree=/ostree/g0-$commit"
    echo "$commit" > "$root/commit"
  fi
  echo "$id" > "$root/role"
  echo "$cmd" > "$root/policy"
  (cd "$root" && find . | LC_ALL=C sort | cpio -o -H newc | gzip -1) > "$id.img"
  printf 'ID=tilanux\nPRETTY_NAME="Tilanux G0 %s"\nVERSION_ID=%s\n' "$id" "$id" > "$id.osrel"
  /usr/lib/systemd/ukify build --linux="kernel/boot/vmlinuz-$kernel" --microcode=ucode.img \
    --initrd="$id.img" --cmdline="$cmd" --os-release="@$id.osrel" --uname="$kernel" \
    --secureboot-private-key=keys/boot --secureboot-certificate=boot.pem --output="transport/$id.efi"
  sbverify --cert boot.pem "transport/$id.efi"
  /usr/lib/systemd/ukify inspect "transport/$id.efi" > "/evidence/$id.sections"
  for section in linux initrd ucode; do
    case "$section" in
      linux) file="${id/R/B}/usr/lib/modules/$kernel/vmlinuz" ;;
      initrd) file="$id.img" ;;
      ucode) file=ucode.img ;;
    esac
    digest=$(awk -v name=".$section:" '$1==name {getline; getline; print $2}' "/evidence/$id.sections")
    echo "$digest  $file" | sha256sum -c -
  done
  grep -F "$cmd" "/evidence/$id.sections"
done

# External transport signatures avoid a reference from a UKI to its own hash.
for id in A B; do
  files=("$id.full" "$id.efi")
  if [[ $id == A ]]; then files+=(BOOTX64.EFI R.efi); else files+=(AB.delta); fi
  (
    cd transport
    echo "tilanux-g0 amd64 $id $GITHUB_SHA $(cat "../$id.commit") $(cat ../A.commit)" > "$id.release"
    sha256sum "${files[@]}" >> "$id.release"
    openssl dgst -sha256 -sign ../keys/release -out "$id.sig" "$id.release"
    cp "$id.release" "$id.sig" /evidence/
  )
done
cp release.pub boot.pem public /evidence/
stat -c '%n %s' transport/* | tee /evidence/sizes
