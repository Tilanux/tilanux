add_library(titanium-shell-clipboard STATIC
    clipboard_history.cpp
    clipboard_history.h
    clipboard_monitor.cpp
    clipboard_monitor.h
    clipboard_store.cpp
    clipboard_store.h
)
target_link_libraries(titanium-shell-clipboard PUBLIC titanium-shell-common)
