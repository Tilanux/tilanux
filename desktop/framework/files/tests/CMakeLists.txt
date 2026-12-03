find_package(GTest REQUIRED)
include(GoogleTest)
find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)

add_executable(files-tests files_test.cpp testing.h)
target_link_libraries(files-tests PRIVATE Tilanux::Files GTest::gtest_main)
gtest_discover_tests(files-tests DISCOVERY_TIMEOUT 30 PROPERTIES TIMEOUT 300)

add_executable(files-mimesniffer-tests mime_sniffer_test.cpp testing.h)
target_link_libraries(files-mimesniffer-tests PRIVATE Tilanux::Files GTest::gtest_main)
gtest_discover_tests(files-mimesniffer-tests)

add_executable(files-thumbnailers-tests thumbnailers_test.cpp testing.h)
target_link_libraries(files-thumbnailers-tests PRIVATE Tilanux::FilesThumbnails GTest::gtest_main)
# The one test that loads a font FILE walks Skia's FreeType typeface
# machinery (SkFontScanner_Make_FreeType), whose own configuration this
# project does not instrument; that code pairs one allocation's new with
# a differently-sized delete of its own, and AddressSanitizer's global
# operators see it. The finding is Skia's, recorded in the repository's
# progress notes with its analysis. The exception is scoped to this one
# suite -- the only code that reaches the path; its other tests load no
# font files, so nothing else could hide behind it, and every test of
# every other suite keeps the check.
gtest_discover_tests(files-thumbnailers-tests PROPERTIES TIMEOUT 120
    ENVIRONMENT "ASAN_OPTIONS=new_delete_type_mismatch=0"
)

# UDisks2 is played on a private session bus.
add_executable(files-volumemanager-tests volume_manager_test.cpp testing.h)
pkg_check_modules(FilesTestSystemd REQUIRED IMPORTED_TARGET libsystemd)
target_link_libraries(files-volumemanager-tests PRIVATE Tilanux::Files GTest::gtest_main PkgConfig::FilesTestSystemd)
add_test(NAME files-volumemanager COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:files-volumemanager-tests>)
