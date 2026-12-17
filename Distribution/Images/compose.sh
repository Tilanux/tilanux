#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
export LC_ALL=C DEBIAN_FRONTEND=noninteractive
test -f /.dockerenv
test "$(cat /sys/class/net/lo/type)" = 772
test "$(ls /sys/class/net)" = lo
cd /work
cp packages.tsv sources.tsv components.tsv indexes builder abi /out/
cp /src/Images/versions /out/
cp pool/linux-image-[0-9]*-amd64_*.deb /out/kernel.deb
cp /packages/builder /out/packages.builder
cp /packages/decisions /out/
cp /packages/dists/trixie-candidate/InRelease /out/construction.InRelease
cp /packages/construction.gpg /out/
cp dists/trixie/InRelease /out/closure.InRelease
cp closure.gpg dists/trixie/main/binary-amd64/Packages /out/
for role in installed recovery; do
  root=/$role
  mmdebstrap --mode=root --variant=essential --format=directory --architectures=amd64 \
    --keyring=/work/closure.gpg --aptopt='APT::Install-Recommends "false"' \
    --include="$(paste -sd, "$role.include")" --customize-hook='bash /src/Images/customize.sh "$1"' \
    trixie "$root" 'deb copy:/work trixie main'
  test ! -e "$root/usr/sbin/policy-rc.d"
  # The build owns these fresh roots. No runtime state is copied in.
  truncate -s0 "$root/etc/machine-id"
  rm -f "$root/var/lib/dbus/machine-id"
  ln -s /etc/machine-id "$root/var/lib/dbus/machine-id"
  for dir in var/lib/apt/lists var/cache/apt var/log tmp var/tmp run; do
    if [[ -d $root/$dir ]]; then find "$root/$dir" -xdev -mindepth 1 -delete; fi
  done
  # Replace the local bootstrap archive with the exact installed sources.
  if [[ -d $root/etc/apt/sources.list.d ]]; then
    find "$root/etc/apt/sources.list.d" -type f ! -name tilanux.sources -delete
  fi
  rm -f "$root"/etc/{apt/sources.list,hostname,resolv.conf} "$root"/var/lib/systemd/random-seed
  ln -s /run/NetworkManager/resolv.conf "$root/etc/resolv.conf"
  printf '127.0.0.1 localhost\n::1 localhost ip6-localhost ip6-loopback\n' >"$root/etc/hosts"
  if [[ $role == installed ]]; then
    install -Dm644 /src/Images/debian.sources "$root/etc/apt/sources.list.d/debian.sources"
    install -Dm644 /src/Debian/debian/tilanux-desktop/debian/tilanux.sources "$root/etc/apt/sources.list.d/tilanux.sources"
    cmp /src/Debian/debian/tilanux-archive-keyring/keys/tilanux-archive-keyring.gpg "$root/usr/share/keyrings/tilanux-archive-keyring.gpg"
    install -Dm644 /branding/config.jsonc "$root/etc/xdg/fastfetch/config.jsonc"
    install -Dm644 /branding/logo.txt "$root/usr/share/tilanux/fastfetch/logo.txt"
  fi
  chroot "$root" dpkg-query -W -f='${binary:Package}\t${Version}\t${Architecture}\t${source:Package}\t${source:Version}\t${db:Status-Status}\n' \
    | sort >"/out/$role.packages"
  mount -t proc -o ro,nosuid,nodev,noexec proc "$root/proc"
  mount -t sysfs -o ro,nosuid,nodev,noexec sysfs "$root/sys"
  chroot "$root" systemctl list-unit-files --no-pager >"/out/$role.units"
  (cd "$root" && getcap -r usr >"/out/$role.capabilities"
    find var/lib/dpkg/info -type f \( -name '*.pre*' -o -name '*.post*' -o -name '*.triggers' \) \
      -print0 | sort -z | xargs -0 sha256sum >"/out/$role.scripts")
  python3 /src/Images/check.py "$role"
  umount "$root/sys" "$root/proc"
  mkdir -p "$root/usr/lib/tilanux"
  python3 /src/Releases/release.py identity >"$root/usr/lib/tilanux/release.json"
  cp "$root/usr/lib/tilanux/release.json" "/out/$role.identity"
  printf 'IMAGE_ID=tilanux\nIMAGE_VERSION=%s\nBUILD_ID=%s\nVARIANT_ID=%s\n' \
    "$SEQUENCE" "$GITHUB_SHA" "$role" >>"$root/usr/lib/os-release"
  cp "$root/boot/initrd.img-$(cat abi)" "/out/$role.initramfs"
done
bash /src/Images/verify-kernel.sh
for role in installed recovery; do
  tar --sort=name --numeric-owner --sparse --acls --xattrs --xattrs-include='*' \
    --mtime="@$SOURCE_DATE_EPOCH" --one-file-system --exclude='./dev/*' -C "/$role" -cf - . \
    | zstd -T2 -6 -o "/out/$role.tar.zst"
  tar --zstd -tf "/out/$role.tar.zst" >"/work/$role.paths"
  if grep -E '(^|/)(AGENTS[.]md|TASKS[.]md|tasklist[.]md|prompt[.]md|Tilanux-System-Architecture-and-Lifecycle-Plan[.]md|signing_key[.]pem|mok[.]key|id_rsa|ssh_host_.*_key|.*[.]deb)$' "/work/$role.paths"; then
    exit 1
  fi
  # Read back representative ACLs, file capabilities, identity and image bytes.
  verify="/work/check-$role"
  mkdir "$verify"
  paths=(./usr/lib/tilanux/release.json "./boot/initrd.img-$(cat abi)")
  if [[ $role == installed ]]; then
    paths+=(./Applications)
    while read -r file _; do paths+=("./$file"); done <"/out/$role.capabilities"
    test -s /out/installed.capabilities
  fi
  tar --zstd --acls --xattrs --xattrs-include='*' -xf "/out/$role.tar.zst" -C "$verify" "${paths[@]}"
  cmp "$verify/usr/lib/tilanux/release.json" "/out/$role.identity"
  cmp "$verify/boot/initrd.img-$(cat abi)" "/out/$role.initramfs"
  if [[ $role == installed ]]; then
    (cd "$verify" && getfacl -cp Applications | grep -Fx default:group:sudo:rwx
      getcap -r usr | sort >caps
      sort /out/installed.capabilities | diff -u - caps)
  fi
  du -sh "/$role"
done
df -h .
