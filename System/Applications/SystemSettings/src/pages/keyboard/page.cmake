find_package(PkgConfig REQUIRED)
pkg_check_modules(SettingsKeyboard REQUIRED IMPORTED_TARGET icu-uc)
target_link_libraries(settings-core PUBLIC PkgConfig::SettingsKeyboard)
# The xkb layout catalog lives in the locale client, which the Setup
# Assistant shares; the page needs no rules reader of its own.
find_package(TilanuxClients REQUIRED COMPONENTS locale)
target_link_libraries(settings-core PUBLIC Tilanux::LocaleClient)
