# What the session, the runtime and the services share: the locale and proxy
# variables every application is started with, the GSettings keyfile and the
# runtime's client, and calls whose pending reply nobody keeps.
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc)
pkg_check_modules(CommonSystemd REQUIRED IMPORTED_TARGET libsystemd)

add_library(tilanux-core-common STATIC
    DetachedCall.cpp
    DetachedCall.h
    DetachedProcess.cpp
    DetachedProcess.h
    Environment.cpp
    Environment.h
    GsettingsKeyfile.cpp
    GsettingsKeyfile.h
    LanguageEnvironment.cpp
    LanguageEnvironment.h
    ProxySettings.cpp
    ProxySettings.h
    RuntimeClient.cpp
    RuntimeClient.h
)
target_include_directories(tilanux-core-common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(tilanux-core-common
    PUBLIC Tilanux::Foundation
    PRIVATE PkgConfig::ICU PkgConfig::CommonSystemd
)
