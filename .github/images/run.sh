#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
mkdir work output branding
cp Distribution/LiveImage/config/includes.chroot/{etc/xdg/fastfetch/config.jsonc,usr/share/tilanux/fastfetch/logo.txt} branding/
SOURCE_DATE_EPOCH=$(git show -s --format=%ct)
export SOURCE_DATE_EPOCH
(( GITHUB_RUN_ATTEMPT < 1000 ))
export SEQUENCE=$(( GITHUB_RUN_NUMBER * 1000 + GITHUB_RUN_ATTEMPT ))
build=(-v "$PWD/Distribution:/src:ro" -w /work -e GITHUB_SHA -e SEQUENCE -e SOURCE_DATE_EPOCH)
inputs=(-v "$PWD/work:/work" -v "$PWD/branding:/branding:ro")
inputs+=(-v "$PWD/inputs/packages:/packages:ro")
df -h .
image=$(bash .github/boot/builder.sh)
docker run --name trixie "${build[@]}" "$image" bash /src/Images/prepare.sh
docker commit trixie tilanux-builder
docker run --rm "${build[@]}" "${inputs[@]}" tilanux-builder bash /src/Images/acquire.sh
# mmdebstrap needs private mounts for /proc and /dev. No physical devices,
# credentials, network or host boot files are made available.
docker run --rm --network=none --cap-add SYS_ADMIN --security-opt apparmor=unconfined \
  "${build[@]}" "${inputs[@]}" -v "$PWD/output:/out" tilanux-builder bash /src/Images/compose.sh
docker run --rm --network=none "${build[@]}" -v "$PWD/output:/out" tilanux-builder bash -euc '
  python3 /src/Releases/release.py compose
  umask 077
  openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -out /key.pem
  openssl pkey -in /key.pem -pubout -out /out/verification.pem
  openssl dgst -sha256 -sign /key.pem -out /out/release.sig /out/release.json
  chmod 644 /out/verification.pem /out/release.sig
'
docker run --rm --network=none "${build[@]}" -v "$PWD/output:/out:ro" \
  -v "$PWD/output/verification.pem:/public.pem:ro" tilanux-builder bash -euc '
  python3 /src/Releases/release.py verify /public.pem
  python3 /src/Releases/test_release.py
'
df -h .
