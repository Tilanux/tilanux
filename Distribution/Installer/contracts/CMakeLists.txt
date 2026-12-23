add_library(installer-common STATIC
    Installer.cpp
    Installer.h
    Partitioning.cpp
    Partitioning.h
)
target_include_directories(installer-common PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(installer-common PUBLIC Tilanux::Foundation)
