#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
source /src/Images/snapshot.sh
apt-get install -yqq --no-install-recommends g++ cmake ninja-build libblkid-dev libfdisk-dev libefiboot-dev libefivar-dev nlohmann-json3-dev libssl-dev libarchive-dev libsystemd-dev libcurl4-openssl-dev
cmake -S /installation -DDISTRIBUTION=/src -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
cmake --build build -j 3
ctest --test-dir build --output-on-failure
cmake -S /src/Boot/UEFI -B installed -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build installed -j 3
