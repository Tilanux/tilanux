# Files: listing, file items, MIME sniffing, file operations with undo, trash,
# file watching and UDisks2 volumes, on the toolkit's base library alone.
# FilesThumbnails adds the freedesktop thumbnail cache and external
# thumbnailers, which decode through the toolkit's UI library.
#   find_package(TitaniumFiles REQUIRED)
#   target_link_libraries(app PRIVATE Titanium::Files Titanium::FilesThumbnails)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Titanium Files requires Linux")
endif()

set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTORCC OFF)

find_package(TitaniumToolkit REQUIRED)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
# Unicode case folding for name search and MIME glob matching, as the toolkit
# already uses it.
pkg_check_modules(FilesIcu REQUIRED IMPORTED_TARGET icu-uc)
# Reads and writes the thumbnail cache's PNG text chunks.
pkg_check_modules(FilesPng REQUIRED IMPORTED_TARGET libpng)

set(FILES_PUBLIC_HEADERS
    background_release.h
    directory_lister.h
    directory_model.h
    error.h
    file_enumerator.h
    file_item.h
    file_path.h
    file_system_url.h
    file_watcher.h
    local_file_system.h
    mime_types.h
    operation_context.h
    task.h
    trash_monitor.h
    url.h
    volume_manager.h
)

titanium_framework_add_library(titanium-files
    TARGET Files
    MODULE files
    EXPORT TitaniumFilesTargets
    SOURCES
        applications_folder.cpp
        applications_folder_p.h
        async_p.cpp
        async_p.h
        directory_lister.cpp
        directory_model.cpp
        error.cpp
        file_enumerator.cpp
        file_item.cpp
        file_path.cpp
        file_system_url.cpp
        file_watcher.cpp
        local_file_system.cpp
        mime_sniffer.cpp
        mime_sniffer_p.h
        mime_types.cpp
        operation_context.cpp
        path_utils_p.h
        posix_p.h
        task.cpp
        trash.cpp
        trash_directory.cpp
        trash_directory_p.h
        trash_monitor.cpp
        url.cpp
        volume_manager.cpp
    HEADERS ${FILES_PUBLIC_HEADERS}
    PUBLIC_LIBRARIES Titanium::ToolkitBase Threads::Threads
    PRIVATE_LIBRARIES PkgConfig::FilesIcu
)
target_compile_definitions(titanium-files PRIVATE _FILE_OFFSET_BITS=64)

titanium_framework_add_library(titanium-files-thumbnails
    TARGET FilesThumbnails
    MODULE files
    EXPORT TitaniumFilesTargets
    SOURCES
        thumbnails/md5_p.cpp
        thumbnails/md5_p.h
        thumbnails/thumbnail_cache.cpp
        thumbnails/thumbnailers.cpp
        thumbnails/thumbnailers_p.h
    HEADERS thumbnails/thumbnail_cache.h
    PUBLIC_LIBRARIES Titanium::Files Titanium::Toolkit
    PRIVATE_LIBRARIES PkgConfig::FilesPng
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

titanium_framework_export(TitaniumFiles TitaniumFilesTargets)
titanium_framework_add_package(TitaniumFiles)
