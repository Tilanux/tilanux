find_package(TilanuxClients REQUIRED COMPONENTS upower powerprofiles audio networkmanager)

add_subdirectory(SystemUIServer/shell/common)
add_subdirectory(SystemUIServer/shell/notification)
add_subdirectory(SystemUIServer/shell/menubar)
add_subdirectory(SystemUIServer/shell/dock)
add_subdirectory(SystemUIServer/shell/launchpad)
add_subdirectory(SystemUIServer/shell/clipboard)
