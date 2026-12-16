#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
source /src/Images/snapshot.sh
apt-get install -yqq --no-install-recommends g++ cmake ninja-build libblkid-dev libfdisk-dev libpam0g-dev \
    libsystemd-dev libcurl4-openssl-dev libjson-c-dev libssl-dev
cmake -S /src/Deployment -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
cmake --build build -j 3
ctest --test-dir build --output-on-failure
# No recovery boot context in the builder. Even root may not start the service.
if build/tilanux-installer-service 2>refusal; then exit 1; fi
grep -F 'Recovery service: /run/tilanux/commit' refusal
