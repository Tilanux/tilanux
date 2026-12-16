# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(installer-common STATIC
    Installer.cpp
    Installer.h
)
target_include_directories(installer-common PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(installer-common PUBLIC Tilanux::Foundation)
