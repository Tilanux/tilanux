add_library(tilanux-desktop-clipboard STATIC
    ClipboardHistory.cpp
    ClipboardHistory.h
    ClipboardMonitor.cpp
    ClipboardMonitor.h
    ClipboardStore.cpp
    ClipboardStore.h
)
target_link_libraries(tilanux-desktop-clipboard PUBLIC tilanux-desktop-common)
