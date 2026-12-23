# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-clipboard STATIC
    ClipboardHistory.cpp
    ClipboardHistory.h
    ClipboardMonitor.cpp
    ClipboardMonitor.h
    ClipboardStore.cpp
    ClipboardStore.h
    MimeIcons.cpp
    MimeIcons.h
)
target_link_libraries(tilanux-shell-clipboard PUBLIC tilanux-shell-hosting)
