#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
# Inputs are the independently authenticated G1 roots in a disposable builder.
abi=$(cat /inputs/abi)
boot=/src/Boot/UEFI
mkdir -p installed/usr/lib/systemd/system/graphical.target.wants
units=installed/usr/lib/systemd/system
mkdir -p "$units/sysinit.target.wants"
cp "$boot"/tilanux-{trial.timer,trial.service,health.service} "$units/"
ln -s ../tilanux-trial.timer "$units/sysinit.target.wants/"
ln -s ../tilanux-health.service installed/usr/lib/systemd/system/graphical.target.wants/
mkdir -p installed/usr/lib/systemd/{journald.conf.d,system.conf.d}
printf '[Journal]\nSystemMaxUse=256M\nRuntimeMaxUse=64M\n' > installed/usr/lib/systemd/journald.conf.d/tilanux.conf
printf '[Manager]\nRuntimeWatchdogSec=5min\n' > installed/usr/lib/systemd/system.conf.d/tilanux.conf
mkdir -p installed/var/log/journal
mv installed/Applications installed/var/
ln -s var/Applications installed/Applications
printf 'tmpfs /Volumes tmpfs mode=1777,nodev,nosuid,size=16M 0 0\n' >>installed/etc/fstab
install -Dm755 build/tilanux-installer-service recovery/usr/lib/tilanux/tilanux-installer-service
# No ordinary user audio or desktop session targets in recovery.
mkdir -p recovery/etc/systemd/user
for unit in wireplumber.service pipewire.service pipewire.socket pipewire-pulse.service pipewire-pulse.socket \
  gnome-keyring-daemon.{service,socket} gcr-ssh-agent.{service,socket} dirmngr.socket gpg-agent{,-browser,-extra,-ssh}.socket; do
  ln -s /dev/null "recovery/etc/systemd/user/$unit"
done
services=recovery/usr/lib/systemd/system
mkdir -p "$services/graphical.target.wants"
for unit in tilanux-recovery tilanux-installer; do
  install -m644 /src/Recovery/"$unit".service "$services/"
  ln -s "../$unit.service" "$services/graphical.target.wants/"
done
install -Dm644 /src/Recovery/tilanux-reinstall.pam recovery/etc/pam.d/tilanux-reinstall
install -Dm644 /src/Recovery/tilanux-recovery.pam recovery/etc/pam.d/tilanux-recovery
install -Dm644 /src/Recovery/00-tilanux-recovery.rules recovery/etc/polkit-1/rules.d/00-tilanux-recovery.rules
install -Dm644 /src/Recovery/org.tilanux.Installer.conf recovery/usr/share/dbus-1/system.d/org.tilanux.Installer.conf
# Only the CC0 still from the exact installed wallpaper package is needed.
mkdir -p recovery/usr/share/backgrounds/tilanux
python3 - <<'PYTHON'
from PIL import Image, ImageEnhance, ImageFilter
with Image.open('installed/usr/share/backgrounds/tilanux/ocean-surf.jpg') as source:
    still = source.resize((1920, 1080), Image.Resampling.LANCZOS).filter(ImageFilter.GaussianBlur(24))
    ImageEnhance.Brightness(still).enhance(.72).save('recovery/usr/share/backgrounds/tilanux/recovery.jpg', quality=92)
PYTHON
install -Dm644 /licenses/CC0-1.0.txt recovery/usr/share/doc/tilanux-recovery/CC0-1.0.txt
echo 'Recovery backdrop adapted from Ocean waves drone view of Palm Coast beach, Lance Asper (CC0). https://commons.wikimedia.org/wiki/File:Ocean_waves_drone_view_of_Palm_Coast_beach.jpg' >recovery/usr/share/doc/tilanux-recovery/backdrop
for role in installed recovery; do
  root=$PWD/$role
  DESTDIR="$root" cmake --install build
  lib="$root/usr/lib/tilanux"
  cp /inputs/abi trust/{boot.pem,commit.pub,release.pub} "$lib/"
  cp /inputs/"$role".packages "$lib/packages"
  cp /inputs/"$role".modules "$lib/modules"
  install -Dm644 /licenses/LicenseRef-Tilanux-Proprietary.txt "$root/usr/share/doc/tilanux-deployment/copyright"
  cp /manager/usr/lib/systemd/systemd-bless-boot "$root/usr/lib/systemd/"
  cp /usr/bin/bootctl "$root/usr/bin/"
  for package in systemd-boot systemd-boot-tools systemd-boot-efi; do
    file=usr/share/doc/$package/copyright
    if [[ -f /manager/$file ]]; then src=/manager; else src=; fi
    install -Dm644 "$src/$file" "$root/$file"
  done
  mkdir -p "$root/sysroot" "$root/var/lib/tilanux" "$root/usr/lib/ostree"
  chmod 700 "$root/var/lib/tilanux"
  echo 1 > "$root/var/lib/tilanux/schema"
  ln -s sysroot/ostree "$root/ostree"
  for dir in home root srv; do
    mv "$root/$dir" "$root/var/"
    ln -s "var/$dir" "$root/$dir"
  done
  for name in dpkg aspell dictionaries-common emacsen-common ispell pam python sgml-base xml-core; do
    if [[ -d $root/var/lib/$name ]]; then
      mv "$root/var/lib/$name" "$lib/"
      ln -s "/usr/lib/tilanux/$name" "$root/var/lib/$name"
    fi
  done
  # The generator only understands upstream bootlink names. prepare-root
  # and tilanux-root provide the verified root and shared var mounts here.
  mkdir -p "$root/etc/systemd/system-generators"
  ln -s /dev/null "$root/etc/systemd/system-generators/ostree-system-generator"
  if [[ $role == recovery ]]; then
    mv "$root/var" "$lib/recovery-var"
    mkdir "$root/var"
  fi
  mv "$root/etc" "$root/usr/etc"
  mkdir "$root/etc"
  mv "$root/boot/vmlinuz-$abi" "$root/usr/lib/modules/$abi/vmlinuz"
  mv "$root/boot/config-$abi" "$root/usr/lib/modules/$abi/config"
  mv "$root/boot/initrd.img-$abi" "$role.img"
  cmp "$role.img" "/inputs/$role.initramfs"
  unmkinitramfs "$role.img" "$role-init"
  (cd "$role-init" && find early* -name '*.bin' | grep -E '(GenuineIntel|AuthenticAMD)')
  init="$role-init/main"
  mv "$init/init" "$init/init.debian"
  cp build/tilanux-root "$init/init"
  ln "$init/init" "$init/usr/bin/tilanux-root"
  mkdir -p "$init/usr/lib/ostree" "$init/etc/ostree"
  cp /usr/lib/ostree/ostree-prepare-root "$init/usr/lib/ostree/"
  ldd /usr/lib/ostree/ostree-prepare-root build/tilanux-root | awk '$2=="=>" && $3 ~ /^\// {print $3}' | sort -u >libs
  while read -r so; do cp -L "$so" "$init/usr/lib/x86_64-linux-gnu/" ; done <libs
  cp "$boot/tilanux" "$init/scripts/"
  cp trust/commit.pub "$init/"
  printf '[composefs]\nenabled=signed\nkeypath=/commit.pub\n' >"$init/usr/lib/ostree/prepare-root.conf"
  # Retain both early cpio archives from the approved initramfs.
  (cd "$role-init" && for early in early*; do
    (cd "$early" && find . | sort | cpio -o -H newc)
  done) >"$role.ucode"
done

python3 - <<'PY'
from PIL import Image
logo = Image.open('installed/usr/share/plymouth/themes/tilanux-logo/logo.png').convert('RGBA')
background = Image.new('RGB', logo.size)
background.paste(logo, mask=logo.getchannel('A'))
background.save('splash.bmp')
PY
ostree --repo=repo init --mode=bare
label_index=0
for label in A B; do
  out="$PWD/$label"
  mkdir "$out"
  export SEQUENCE=$((GITHUB_RUN_ID * 2 + (label_index+=1)))
  for role in installed recovery; do
    ref=$label-$role
    lib=$role/usr/lib/tilanux
    echo "$SEQUENCE" >"$lib/sequence"
    python3 /src/Releases/release.py identity >"$lib/release.json"
    cp "$lib/release.json" "$out/$role.identity"
    sed -i "s/^IMAGE_VERSION=.*/IMAGE_VERSION=$SEQUENCE/;s/^BUILD_ID=.*/BUILD_ID=$GITHUB_SHA/" "$role/usr/lib/os-release"
    echo "$SEQUENCE" > "$role/usr/etc/tilanux-version"
    ostree --repo=repo commit -b "$ref" -s "$GITHUB_SHA $ref" --generate-composefs-metadata \
      --add-metadata-string="version=$SEQUENCE" --tree="dir=$role"
    ostree --repo=repo sign --keys-file=keys/commit "$ref"
    ostree --repo=repo sign --verify --keys-file=trust/commit.pub "$ref"
    commit=$(ostree --repo=repo rev-parse "$ref")
    echo "$commit" >"$ref.commit"
    init="$role-init/main"
    entry=tilanux-$SEQUENCE
    if [[ $role == recovery ]]; then entry=tilanux-recovery-$SEQUENCE; fi
    echo "$entry" >"$init/entry"
    echo "$commit" >"$init/commit"
    cp "$lib/release.json" "$init/identity"
    cmd="quiet splash panic=5 boot=tilanux noresume ostree=/ostree/tilanux-$commit"
    echo "$cmd" >"$init/policy"
    (cd "$init" && find . | sort | cpio -o -H newc | zstd -T2 -1) >"$ref.initrd"
    kernel="$role/usr/lib/modules/$abi/vmlinuz"
    /usr/lib/systemd/ukify build --linux="$kernel" --microcode="$role.ucode" --initrd="$ref.initrd" \
      --cmdline="$cmd" --os-release="@$role/usr/lib/os-release" --uname="$abi" --splash=splash.bmp \
      --secureboot-private-key=keys/boot --secureboot-certificate=trust/boot.pem --output="$out/$role.efi"
    sbverify --cert trust/boot.pem "$out/$role.efi"
    /usr/lib/systemd/ukify inspect "$out/$role.efi" >"/evidence/$ref.sections"
    grep -F "$cmd" "/evidence/$ref.sections"
    for section in linux initrd ucode splash; do
      case "$section" in
        linux) file=$kernel ;;
        initrd) file=$ref.initrd ;;
        ucode) file=$role.ucode ;;
        splash) file=splash.bmp ;;
      esac
      hash=$(awk -v name=".$section:" '$1==name {getline; getline; print $2}' "/evidence/$ref.sections")
      echo "$hash  $file" | sha256sum -c -
    done
    if [[ $role == installed ]]; then payload=system.full; else payload=recovery.runtime; fi
    # Pack only this ref's reachable object closure. EROFS is transport only.
    ostree --repo="$ref.repo" init --mode=bare
    ostree --repo="$ref.repo" pull-local repo "$commit"
    mkfs.erofs --quiet -zlz4 "$out/$payload" "$ref.repo"
  done
  if [[ $label == B ]]; then
    ostree --repo=repo static-delta generate --from=A-installed --to=B-installed --inline \
      --min-fallback-size=0 --filename="$out/$(cat A-installed.commit).delta"
  fi
  if [[ $label == A ]]; then
    cp manager.efi "$out/"
  else
    # Exercise replacement using another signed build of the same approved
    # systemd version. Never change the firmware trust store on the guest.
    sbsign --key keys/boot --cert trust/boot.pem --output "$out/manager.efi" \
      /usr/lib/systemd/boot/efi/systemd-bootx64.efi
    sbverify --cert trust/boot.pem "$out/manager.efi"
    if cmp -s manager.efi "$out/manager.efi"; then exit 1; fi
  fi
  python3 "$boot/manifest.py" "$label"
  openssl dgst -sha256 -sign keys/release -out "$out/release.sig" "$out/release.json"
  mkdir "/evidence/$label"
  cp "$out"/release.* "/evidence/$label/"
  du -sh "$out"/*
done
