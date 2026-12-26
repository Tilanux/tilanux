# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

set(TILANUX_FOUNDATION_PUBLIC_HEADERS
    AutoReset.h
    BlockDeviceLock.h
    ByteStream.h
    Collator.h
    CommandLine.h
    DBus.h
    DBusTypes.h
    DirectoryLock.h
    ElapsedTimer.h
    EventLoop.h
    File.h
    FileWatcher.h
    Geometry.h
    Hash.h
    I18n.h
    JSON.h
    LocalSocket.h
    Locale.h
    Logging.h
    InstallationSessionReservation.h
    InstallationShell.h
    LruCache.h
    Paths.h
    PendingCalls.h
    Process.h
    PropertyList.h
    Region.h
    SessionLanguage.h
    SetupHandoff.h
    Settings.h
    Signal.h
    Strings.h
    ThreadPool.h
    Timer.h
    Transform.h
    URL.h
    UUID.h
    WeakPtr.h
)

add_library(tilanux-foundation SHARED
    Collator.cpp
    CommandLine.cpp
    DBus.cpp
    EventLoop.cpp
    File.cpp
    FileWatcher.cpp
    Geometry.cpp
    Hash.cpp
    I18n.cpp
    JSON.cpp
    LocalSocket.cpp
    Locale.cpp
    Logging.cpp
    Paths.cpp
    Process.cpp
    PropertyList.cpp
    Region.cpp
    SessionLanguage.cpp
    Settings.cpp
    Strings.cpp
    ThreadPool.cpp
    Timer.cpp
    Transform.cpp
    URL.cpp
    UUID.cpp
)

add_library(Tilanux::Foundation ALIAS tilanux-foundation)

set_target_properties(tilanux-foundation PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME Foundation
)

target_include_directories(tilanux-foundation
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tilanux-foundation>
)

target_compile_definitions(tilanux-foundation PRIVATE
    TILANUX_LOCALE_DIR="${CMAKE_INSTALL_FULL_LOCALEDIR}"
)

target_link_libraries(tilanux-foundation
    PRIVATE
        PkgConfig::Icu
        PkgConfig::Systemd
        Threads::Threads
)

install(TARGETS tilanux-foundation EXPORT TilanuxFoundationTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(FILES ${TILANUX_FOUNDATION_PUBLIC_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-foundation/base
)
