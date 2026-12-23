# Files: listing, file items, MIME sniffing, file operations with undo, trash,
# file watching and UDisks2 volumes, on the toolkit's base library alone.
# FilesThumbnails adds the freedesktop thumbnail cache and external
# thumbnailers, which decode through the toolkit's UI library.
#   find_package(TilanuxFiles REQUIRED)
#   target_link_libraries(app PRIVATE Tilanux::Files Tilanux::FilesThumbnails)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Tilanux Files requires Linux")
endif()

set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTORCC OFF)

find_package(TilanuxUI REQUIRED)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
# Unicode case folding for name search and MIME glob matching, as the toolkit
# already uses it.
pkg_check_modules(FilesIcu REQUIRED IMPORTED_TARGET icu-uc)
# Reads and writes the thumbnail cache's PNG text chunks.
pkg_check_modules(FilesPng REQUIRED IMPORTED_TARGET libpng)

set(FILES_PUBLIC_HEADERS
    BackgroundRelease.h
    DirectoryLister.h
    DirectoryModel.h
    Error.h
    FileEnumerator.h
    FileItem.h
    FilePath.h
    FileSystemURL.h
    FileWatcher.h
    LocalFileSystem.h
    MimeTypes.h
    OperationContext.h
    Task.h
    TrashMonitor.h
    URL.h
    VolumeManager.h
)

tilanux_framework_add_library(tilanux-files
    TARGET Files
    MODULE files
    EXPORT TilanuxFilesTargets
    SOURCES
        ApplicationsFolder.cpp
        ApplicationsFolderP.h
        AsyncP.cpp
        AsyncP.h
        DirectoryLister.cpp
        DirectoryModel.cpp
        Error.cpp
        FileEnumerator.cpp
        FileItem.cpp
        FilePath.cpp
        FileSystemURL.cpp
        FileWatcher.cpp
        LocalFileSystem.cpp
        MimeSniffer.cpp
        MimeSnifferP.h
        MimeTypes.cpp
        OperationContext.cpp
        PathUtilsP.h
        PosixP.h
        Task.cpp
        Trash.cpp
        TrashDirectory.cpp
        TrashDirectoryP.h
        TrashMonitor.cpp
        URL.cpp
        VolumeManager.cpp
    HEADERS ${FILES_PUBLIC_HEADERS}
    PUBLIC_LIBRARIES Tilanux::LaunchServices Threads::Threads
    PRIVATE_LIBRARIES PkgConfig::FilesIcu
)
target_compile_definitions(tilanux-files PRIVATE _FILE_OFFSET_BITS=64)

tilanux_framework_add_library(tilanux-files-thumbnails
    TARGET FilesThumbnails
    MODULE files
    EXPORT TilanuxFilesTargets
    SOURCES
        thumbnails/Md5P.cpp
        thumbnails/Md5P.h
        thumbnails/ThumbnailCache.cpp
        thumbnails/Thumbnailers.cpp
        thumbnails/ThumbnailersP.h
    HEADERS thumbnails/ThumbnailCache.h
    PUBLIC_LIBRARIES Tilanux::Files Tilanux::UI
    PRIVATE_LIBRARIES PkgConfig::FilesPng
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

tilanux_framework_export(TilanuxFiles TilanuxFilesTargets)
tilanux_framework_add_package(TilanuxFiles)
