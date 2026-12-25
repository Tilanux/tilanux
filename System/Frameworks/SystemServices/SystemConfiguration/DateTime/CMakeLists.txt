find_package(PkgConfig REQUIRED)
pkg_check_modules(ICU REQUIRED icu-uc icu-i18n)

tilanux_add_client(timedate TARGET TimeDateClient
    SOURCES TimeDate.cpp TimeZoneCatalog.cpp
    HEADERS TimeDate.h TimeZoneCatalog.h
)

# ICU folds case for the time-zone search the Unicode way. It stays an
# implementation detail, linked privately by name and path rather than as an
# imported target, which the installed package would have to recreate.
target_include_directories(tilanux-timedate-client PRIVATE ${ICU_INCLUDE_DIRS})
target_link_libraries(tilanux-timedate-client PRIVATE ${ICU_LIBRARIES})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
