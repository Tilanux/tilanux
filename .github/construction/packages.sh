#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
source Distribution/Images/snapshot.sh
apt-get install -yqq --no-install-recommends build-essential curl devscripts equivs git minisign xz-utils \
  gpgv gnupg appstream-compose apt-utils librsvg2-common python3
git config --global --add safe.directory /src
packaging=Distribution/Debian/debian
suite=trixie-nightly
old=/baseline/dists/$suite
gpgv --keyring "$PWD/$packaging/tilanux-archive-keyring/keys/tilanux-archive-keyring.gpg" "$old/InRelease"
echo "0e2f54879ea85a14043d08da09b23f79556d5ae9302e3fd7a3a65e51d4039e22  $old/InRelease" | sha256sum -c -
echo "6798290f84588f8d63bc248cb281269ed673d6724df24b4b986a77ced728a5e2  $old/manifest.tsv" | sha256sum -c -
grep -Fx '# revision: e8e86a5709300282815a9ba53d6a1563fb55a9a3' "$old/manifest.tsv"
candidate=/baseline/candidate/dists/trixie-candidate
gpgv --keyring /baseline/candidate/construction.gpg "$candidate/InRelease"
grep -F " $(sha256sum "$candidate/manifest.tsv" | cut -d' ' -f1) $(stat -c%s "$candidate/manifest.tsv") manifest.tsv" "$candidate/InRelease"
"$packaging/fingerprint.sh" --prev "$candidate/manifest.tsv" --out /plan | tee /decisions
mkdir /resume
while read -r project source version fingerprint; do
  if grep -Fxq "reuse $project $version" /decisions; then
    cp -r "/baseline/candidate/pool/trixie-candidate/main/$source" "/resume/$project"
  fi
done </plan
# Vendor inputs are only needed on a cache miss, including a toolchain rebuild.
if grep -q '^build tilanux-bootloader ' /decisions; then
  apt-get install -yqq --no-install-recommends meson ninja-build python3-pyelftools python3-pefile \
    python3-jinja2 libcap-dev libmount-dev libblkid-dev gperf pkg-config sbsigntool openssl
  signer=$(mktemp -d)
  openssl req -newkey rsa:3072 -nodes -x509 -days 90 -subj "/CN=Tilanux disposable EFI candidate/" \
    -keyout "$signer/key" -out "$signer/cert"
  efi=Distribution/Boot/UEFI
  bash "$efi/systemd-boot/build.sh" "$efi/signed" "$signer/cert" "$signer/key"
  unlink "$signer/key"
fi
if grep -q '^build tilanux-toolkit ' /decisions; then
  System/Library/Frameworks/TilanuxUI/scripts/fetch-skia.sh
fi
if grep -q '^build tilanux-framework ' /decisions; then
  System/Library/Frameworks/SystemServices/scripts/fetch-pdfium.sh
fi
if grep -q '^build tilanux-ghostty-vt ' /decisions; then
  zig_bin=$("$packaging/tilanux-ghostty-vt/fetch-zig.sh" /opt)
  export PATH="$zig_bin:$PATH"
fi
"$packaging/build.sh" --snapshot --resume /resume --install --emit-manifest /built
diff -u /plan /built
dpkg-query -W -f='${binary:Package}\t${Version}\t${source:Package}\t${source:Version}\n' >/archive/builder
cp /decisions /archive/
git rev-parse HEAD:System HEAD:Recovery HEAD:LICENSES/CC-BY-SA-4.0.txt HEAD:Distribution/Debian HEAD:Distribution/Boot HEAD:Distribution/Releases/native HEAD:Distribution/RecoveryDeployment \
  HEAD:Distribution/Images/snapshot.sh > /archive/inputs
{
  echo "# revision: $GITHUB_SHA"
  cat /built
} >/manifest
GNUPGHOME=$(mktemp -d)
export GNUPGHOME
gpg --batch --passphrase '' --quick-generate-key 'Tilanux construction test' rsa3072 sign 0
fingerprint=$(gpg --list-keys --with-colons | awk -F: '$1=="fpr" {print $10}')
gpg --export "$fingerprint" >/archive/construction.gpg
"$packaging/publish.sh" --key "$fingerprint" --manifest /manifest trixie-candidate /archive
cd /archive/dists/trixie-candidate
gpgv --keyring /archive/construction.gpg InRelease
grep -F " $(sha256sum manifest.tsv | cut -d' ' -f1) $(stat -c%s manifest.tsv) manifest.tsv" InRelease
