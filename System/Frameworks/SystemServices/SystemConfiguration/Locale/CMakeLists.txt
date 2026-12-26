find_package(PkgConfig REQUIRED)
pkg_check_modules(LOCALE_XKB_RULES REQUIRED expat icu-uc icu-i18n)

tilanux_add_client(locale TARGET LocaleClient
    SOURCES KeyboardLayouts.cpp Locale.cpp
    HEADERS KeyboardLayouts.h Locale.h
)
# Expat reads the xkb rules file and ICU sorts the layouts by name. Both stay
# implementation details, linked privately by name and path rather than as
# imported targets, which the installed package would have to recreate.
target_include_directories(tilanux-locale-client PRIVATE ${LOCALE_XKB_RULES_INCLUDE_DIRS})
target_link_libraries(tilanux-locale-client PRIVATE ${LOCALE_XKB_RULES_LIBRARIES})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
