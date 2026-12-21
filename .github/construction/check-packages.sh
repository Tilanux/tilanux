#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
source /snapshot.sh
mode=$1
source_file=/etc/apt/sources.list.d/construction.list
install_packages() {
  apt-get install -yqq --no-install-recommends "$@"
}
if [[ $mode == upgrade ]]; then
  echo 'deb [signed-by=/baseline.gpg] file:/baseline trixie-nightly main' >"$source_file"
  apt-get update -qq --error-on=any
  install_packages tilanux-system tilanux-computer-use
  test -s /etc/apt/sources.list.d/tilanux.sources
  useradd --create-home --groups sudo legacy
  install -m 600 -o legacy -g legacy /etc/debian_version /home/legacy/retained
  sha256sum /home/legacy/retained > /before
  getent passwd legacy >/legacy
  id legacy >>/legacy
  mv /etc/apt/sources.list.d/tilanux.sources /tmp/
fi
echo 'deb [signed-by=/archive/construction.gpg] file:/archive trixie-candidate main' >"$source_file"
apt-get update -qq --error-on=any
if [[ $mode == sdk ]]; then
  install_packages tilanux-system-clients
  test ! -e /usr/bin/tilanux-compositor
  test ! -e /usr/bin/tilanux-dm
  if dpkg-query -W -f='${db:Status-Status}' tilanux-ui1 2>/dev/null | grep -Fx installed; then exit 1; fi
  install_packages cmake g++ make fonts-inter tilanux-framework-dev
  test ! -e /usr/include/tilanux-ui/platform
  cmake -S /example -B /consumer -DCMAKE_BUILD_TYPE=Release
  cmake --build /consumer --parallel
  /consumer/document-list --verify /example/Main.cpp /example/CMakeLists.txt
  for lib in foundation launch system resources files udisks-client networkmanager-client accounts-client; do
    ldd "/usr/lib/x86_64-linux-gnu/libtilanux-$lib.so" | tee /dependencies
    if grep -Ei 'tilanux-ui|tilanux-graphics|wayland|libEGL|libGLES|not found' /dependencies; then exit 1; fi
  done
  exit 0
fi
if [[ $mode == upgrade ]]; then
  apt-get -y --no-remove --with-new-pkgs --no-install-recommends upgrade
  sha256sum -c /before
  { getent passwd legacy; id legacy; } | diff -u /legacy -
  test "$(stat -c %U:%a /home/legacy/retained)" = legacy:600
  test -z "$(apt-mark showhold)"
  test -z "$(dpkg --audit)"
  test ! -e /var/lib/tilanux/setup.json
  test ! -e /var/lib/tilanux-recovery
  test ! -e /boot/efi/EFI/Tilanux
  dpkg-query -W -f='${binary:Package}\n' > /baseline-upgraded
  if grep -E '^tilanux-(recovery|bootloader)' /baseline-upgraded; then exit 1; fi
else
  install_packages tilanux-system tilanux-computer-use
fi
test -s /usr/share/flatpak/remotes.d/flathub.flatpakrepo
cmp /expected /usr/lib/os-release
dpkg-query -W -f='${binary:Package}\t${source:Package}\t${Version}\n' >/packages
awk 'NR==FNR {v[$2]=$3;next} ($2 in v) {print; if ($3!=v[$2]) exit 1}' \
  /archive/dists/trixie-candidate/manifest.tsv /packages
for name in tilanux-computer-use tilanux-system tilanux-core tilanux-dm tilanux-compositor; do
  dpkg-query -W -f='${db:Status-Status}' "$name" | grep -x installed
done
dpkg-query -S /usr/bin/tilanux-compositor /usr/libexec/tilanux-auth-helper /usr/libexec/tilanux-motion-decoder
ldd /usr/bin/tilanux-disk-utility | grep -F libtilanux-udisks-client
tilanux-compositor --help > /help
grep -F -- --login /help
if grep -F -- --recovery /help; then exit 1; fi
if [[ $mode == clean ]]; then
  test ! -e /usr/bin/tilanux-installer
  test ! -e /usr/libexec/tilanux-recovery-shell
  test ! -e /etc/xdg/autostart/tilanux-installer.desktop
  test ! -e /usr/share/applications/tilanux-installer.desktop
  apt-get remove -y tilanux-release
  grep -x ID=debian /usr/lib/os-release
  if dpkg-divert --list | grep os-release; then exit 1; fi
  install_packages tilanux-system
  cmp /expected /usr/lib/os-release
  dpkg-divert --list | grep 'by tilanux-release'
fi
apt-get check
