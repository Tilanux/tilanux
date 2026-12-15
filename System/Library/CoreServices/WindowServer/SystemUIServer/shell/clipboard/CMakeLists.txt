add_library(tilanux-shell-clipboard STATIC
    ClipboardHistory.cpp
    ClipboardHistory.h
    ClipboardMonitor.cpp
    ClipboardMonitor.h
    ClipboardStore.cpp
    ClipboardStore.h
)
target_link_libraries(tilanux-shell-clipboard PUBLIC tilanux-shell-common)
