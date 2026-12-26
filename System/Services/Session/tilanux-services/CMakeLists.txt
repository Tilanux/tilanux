project(tilanux-services)
set(TARGET tilanux-services)

find_package(TilanuxUI REQUIRED)
find_package(TilanuxClients REQUIRED COMPONENTS accounts display packagekit powerprofiles)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ServicesSystemd REQUIRED IMPORTED_TARGET libsystemd)
pkg_check_modules(ServicesFontconfig REQUIRED IMPORTED_TARGET fontconfig)
pkg_check_modules(ServicesIcu REQUIRED IMPORTED_TARGET icu-uc)

add_subdirectory(clipboard)
add_subdirectory(idle)

file(READ appearance/fontconfig.conf FONTCONFIG_TEMPLATE)
configure_file(appearance/fontconfig_template.h.in ${CMAKE_CURRENT_BINARY_DIR}/fontconfig_template.h @ONLY)

add_executable(${TARGET}
    Main.cpp
    Application.cpp
    Application.h
    DBusCall.h
    Log.cpp
    Log.h
    Notification.cpp
    Notification.h
    appearance/FontconfigWriter.cpp
    appearance/FontconfigWriter.h
    appearance/GtkSettings.cpp
    appearance/GtkSettings.h
    appearance/LoginBackground.cpp
    appearance/LoginBackground.h
    appearance/ThemeManager.cpp
    appearance/ThemeManager.h
    appearance/WallpaperManager.cpp
    appearance/WallpaperManager.h
    battery/Battery.cpp
    battery/Battery.h
    battery/BatteryWarning.cpp
    battery/BatteryWarning.h
    battery/PowerSupply.cpp
    battery/PowerSupply.h
    battery/Upower.h
    brightness/BrightnessManager.cpp
    brightness/BrightnessManager.h
    brightness/DdcWorker.cpp
    brightness/DdcWorker.h
    bundlerunner/BundleRunner.cpp
    bundlerunner/BundleRunner.h
    bundlerunner/InstallDialog.cpp
    bundlerunner/InstallDialog.h
    crash/Coredump.cpp
    crash/Coredump.h
    crash/CoredumpJournal.cpp
    crash/CoredumpJournal.h
    crash/CrashDialog.cpp
    crash/CrashDialog.h
    crash/CrashManager.cpp
    crash/CrashManager.h
    locale/Language.cpp
    locale/Language.h
    nightlight/NightLight.cpp
    nightlight/NightLight.h
    permissions/PermissionManager.cpp
    permissions/PermissionManager.h
    permissions/PermissionPrompt.cpp
    permissions/PermissionPrompt.h
    power/DisplayPolicy.cpp
    power/DisplayPolicy.h
    power/PowerManager.cpp
    power/PowerManager.h
    proxy/ProxyService.cpp
    proxy/ProxyService.h
    schedule/ScheduledFeature.cpp
    schedule/ScheduledFeature.h
    schedule/ScheduleUtils.cpp
    schedule/ScheduleUtils.h
    softwareupdate/SoftwareUpdate.cpp
    softwareupdate/SoftwareUpdate.h
)
target_include_directories(${TARGET} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/schedule
    ${CMAKE_CURRENT_BINARY_DIR}
)
set_target_properties(${TARGET} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)

target_compile_definitions(${TARGET} PRIVATE
        TILANUX_GTK_CSS_DIR="${CMAKE_INSTALL_FULL_DATAROOTDIR}/${TARGET}/gtk"
        # The compositor package's decoding helper, which checks and makes the
        # poster of a motion wallpaper the user imports.
        TILANUX_MOTION_DECODER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-motion-decoder"
)

target_link_libraries(${TARGET} PRIVATE
        Tilanux::UI
        Tilanux::AccountsClient
        Tilanux::DisplayClient
        Tilanux::PackageKitClient
        Tilanux::PowerProfilesClient
        tilanux-session-environment
        tilanux-clipboard-backend
        tilanux-idle-backend
        PkgConfig::ServicesSystemd
        PkgConfig::ServicesFontconfig
        PkgConfig::ServicesIcu
)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES appearance/gtk/gtk-3.0.css appearance/gtk/gtk-4.0.css
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/${TARGET}/gtk)
install(FILES appearance/56-tilanux-sans.conf DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/fonts/conf.d)
install(FILES brightness/60-tilanux-ddc.rules DESTINATION lib/udev/rules.d)
install(FILES brightness/tilanux-ddc.conf DESTINATION lib/modules-load.d)
