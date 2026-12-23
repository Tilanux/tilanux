find_package(TilanuxClients REQUIRED COMPONENTS upower powerprofiles audio networkmanager)

add_subdirectory(${TILANUX_SHELLS_DIR}/common ${PROJECT_BINARY_DIR}/Shells/common)
add_subdirectory(${TILANUX_SHELLS_DIR}/notification ${PROJECT_BINARY_DIR}/Shells/notification)
add_subdirectory(${TILANUX_SHELLS_DIR}/menubar ${PROJECT_BINARY_DIR}/Shells/menubar)
add_subdirectory(${TILANUX_SHELLS_DIR}/dock ${PROJECT_BINARY_DIR}/Shells/dock)
add_subdirectory(${TILANUX_SHELLS_DIR}/launchpad ${PROJECT_BINARY_DIR}/Shells/launchpad)
add_subdirectory(${TILANUX_SHELLS_DIR}/clipboard ${PROJECT_BINARY_DIR}/Shells/clipboard)
