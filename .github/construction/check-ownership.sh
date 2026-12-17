#!/bin/bash
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
set -euo pipefail
build=build/tilanux-compositor
cd "$build"
ninja -t commands tilanux-window-server >engine.commands
if grep -F '/DesktopShell/' engine.commands; then
    echo 'The window server requires private desktop sources' >&2
    exit 1
fi
nm -C --defined-only libtilanux-window-server.a >engine.symbols
nm -C --defined-only DesktopShell/libtilanux-desktop-shell.a >desktop.symbols
grep -F 'tilanux::backend::DisplaySeat::open(' engine.symbols
grep -Fm1 'tilanux::core::DesktopComposition::initShell()' desktop.symbols
if grep -E 'DesktopComposition|tilanux::shell::|tilanux::auth::' engine.symbols; then exit 1; fi
ldd tilanux-compositor >desktop.libs
if grep -E 'libgst|not found' desktop.libs; then exit 1; fi
grep -F libtilanux-ui desktop.libs
