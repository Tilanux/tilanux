# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

find_package(GTest REQUIRED)
include(GoogleTest)

# Linked against the base library alone, which proves it needs no display.
add_executable(tilanux-foundation-tests
    base/ApplicationBundleTest.cpp
    base/CollatorTest.cpp
    base/DBusTest.cpp
    base/DesktopEntryTest.cpp
    base/EventLoopTest.cpp
    base/FileTest.cpp
    base/HashTest.cpp
    base/HelpersTest.cpp
    base/I18nTest.cpp
    base/IoHelpersTest.cpp
    base/GeometryTest.cpp
    base/JSONTest.cpp
    base/LocaleTest.cpp
    base/LoggingTest.cpp
    base/MimeTest.cpp
    base/ProcessTest.cpp
    base/PropertyListTest.cpp
    base/RegionTest.cpp
    base/SettingsTest.cpp
    base/SignalTest.cpp
    base/StringsTest.cpp
    base/ThreadPoolTest.cpp
    base/TimerTest.cpp
    base/TransformTest.cpp
    base/UserDirectoryTest.cpp
)

target_link_libraries(tilanux-foundation-tests PRIVATE Tilanux::LaunchServices GTest::gtest_main)

gtest_discover_tests(tilanux-foundation-tests PROPERTIES FIXTURES_REQUIRED isolation)

# Link drawing without an Application, window host or UI library.
add_executable(tilanux-graphics-tests BitmapTest.cpp)
target_link_libraries(tilanux-graphics-tests PRIVATE tilanux-rendering Tilanux::CoreGraphics
    skia PkgConfig::ImageCodecs PkgConfig::WaylandClient GTest::gtest_main)
gtest_discover_tests(tilanux-graphics-tests PROPERTIES FIXTURES_REQUIRED isolation)

add_executable(tilanux-ui-tests
    Main.cpp
    AboutDialogTest.cpp
    AnimationTest.cpp
    Canvas2dTest.cpp
    BubbleShapeTest.cpp
    ClipboardTest.cpp
    ColorProfileTest.cpp
    ColorTest.cpp
    ControlsTest.cpp
    DropDownPopupTest.cpp
    FastBlurTest.cpp
    FileDropAreaTest.cpp
    FontFileTest.cpp
    FrameCostTest.cpp
    HeaderBackdropTest.cpp
    GlyphRunTest.cpp
    ImageFormatsTest.cpp
    ImageInfoTest.cpp
    ImageViewTest.cpp
    InputTest.cpp
    LabelTest.cpp
    LanguageChangeTest.cpp
    LayoutCostTest.cpp
    LayoutTest.cpp
    LineBreaksTest.cpp
    MenuTest.cpp
    PainterTest.cpp
    PixelTest.cpp
    CellLayoutTest.cpp
    RoundImageButtonTest.cpp
    ScrollTest.cpp
    ShellProtocolTest.cpp
    TestDriverTest.cpp
    TextAreaTest.cpp
    TextCostTest.cpp
    TextFieldTest.cpp
    TextLayoutTest.cpp
    TextMetricsTest.cpp
    WindowTest.cpp
    WindowTabBarTest.cpp
    WindowHintsTest.cpp
    WindowRestoreTest.cpp
    ZoomableImageViewTest.cpp
    CompositingTest.cpp
    BackdropTest.cpp
    TestViews.h
)

configure_file(data/fonts.conf.in ${CMAKE_CURRENT_BINARY_DIR}/fonts.conf @ONLY)

# The image tests write their files with the codecs' own encoders.
pkg_check_modules(ImageTestEncoders REQUIRED IMPORTED_TARGET libjpeg libpng libwebp libtiff-4 libjxl zlib)
target_link_libraries(tilanux-ui-tests PRIVATE tilanux-ui GTest::gtest PkgConfig::ImageTestEncoders)
target_compile_definitions(tilanux-ui-tests
    PRIVATE TILANUX_UI_PROTOCOL_DIR="${TILANUX_PROTOCOLS}"
    TILANUX_UI_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    TILANUX_UI_TEST_FONTS_CONF="${CMAKE_CURRENT_BINARY_DIR}/fonts.conf")

gtest_discover_tests(tilanux-ui-tests PROPERTIES FIXTURES_REQUIRED isolation)
# Read after the discovered tests, which it needs to exist.
set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES ${CMAKE_CURRENT_SOURCE_DIR}/serial_tests.cmake)

# One Application per process: the embedded platform gets its own binary.
add_executable(tilanux-ui-embedded-tests
    embedded/Main.cpp
    embedded/EmbeddedWindowTest.cpp
    embedded/EmbeddedControlsTest.cpp
    embedded/EmbeddedGPUTest.cpp
    embedded/EmbeddedHostTest.cpp
)

target_link_libraries(tilanux-ui-embedded-tests PRIVATE tilanux-ui GTest::gtest PkgConfig::Xkbcommon
    PkgConfig::Egl PkgConfig::GlesV2)
target_compile_definitions(tilanux-ui-embedded-tests
    PRIVATE TILANUX_UI_TEST_FONTS_CONF="${CMAKE_CURRENT_BINARY_DIR}/fonts.conf")

gtest_discover_tests(tilanux-ui-embedded-tests PROPERTIES FIXTURES_REQUIRED isolation)

# The GL interface Skia gets, read with a Skia of the test's own.
add_executable(tilanux-ui-gl-interface-tests gpu/GLInterfaceTest.cpp)
target_link_libraries(tilanux-ui-gl-interface-tests PRIVATE tilanux-ui skia GTest::gtest GTest::gtest_main)
gtest_discover_tests(tilanux-ui-gl-interface-tests PROPERTIES FIXTURES_REQUIRED isolation)

# A headless application on the test's session bus, in a process of its own.
add_executable(tilanux-ui-headless-bus-tests headless_bus/HeadlessBusTest.cpp)
target_link_libraries(tilanux-ui-headless-bus-tests PRIVATE tilanux-ui GTest::gtest)
gtest_discover_tests(tilanux-ui-headless-bus-tests PROPERTIES FIXTURES_REQUIRED isolation)

# A connection against a minimal compositor in the test, on libwayland-server.
pkg_check_modules(WaylandServer REQUIRED IMPORTED_TARGET wayland-server)
set(TEST_PROTOCOL_DIR ${CMAKE_CURRENT_BINARY_DIR}/wayland-protocols)
file(MAKE_DIRECTORY ${TEST_PROTOCOL_DIR})
set(TEST_PROTOCOL_SOURCES)
foreach(xml
        stable/xdg-shell/xdg-shell.xml
        stable/viewporter/viewporter.xml
        staging/fractional-scale/fractional-scale-v1.xml
        unstable/pointer-gestures/pointer-gestures-unstable-v1.xml
        unstable/xdg-output/xdg-output-unstable-v1.xml)
    get_filename_component(name ${xml} NAME_WE)
    set(code ${TEST_PROTOCOL_DIR}/${name}-protocol.c)
    set(header ${TEST_PROTOCOL_DIR}/${name}-server-protocol.h)
    add_custom_command(OUTPUT ${code}
        COMMAND ${WAYLAND_SCANNER} private-code ${WAYLAND_PROTOCOLS_DATADIR}/${xml} ${code}
        DEPENDS ${WAYLAND_PROTOCOLS_DATADIR}/${xml} VERBATIM)
    add_custom_command(OUTPUT ${header}
        COMMAND ${WAYLAND_SCANNER} server-header ${WAYLAND_PROTOCOLS_DATADIR}/${xml} ${header}
        DEPENDS ${WAYLAND_PROTOCOLS_DATADIR}/${xml} VERBATIM)
    list(APPEND TEST_PROTOCOL_SOURCES ${code} ${header})
endforeach()
# The project's own protocols, for a compositor that records their requests.
foreach(name tilanux-window-hints-v1 tilanux-window-placement-v1 tilanux-status-item-v1
        tilanux-main-menu-v1 tilanux-surface-blur-v1)
    set(code ${TEST_PROTOCOL_DIR}/${name}-protocol.c)
    set(header ${TEST_PROTOCOL_DIR}/${name}-server-protocol.h)
    set(xml ${TILANUX_PROTOCOLS}/${name}.xml)
    add_custom_command(OUTPUT ${code}
        COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${code}
        DEPENDS ${xml} VERBATIM)
    add_custom_command(OUTPUT ${header}
        COMMAND ${WAYLAND_SCANNER} server-header ${xml} ${header}
        DEPENDS ${xml} VERBATIM)
    list(APPEND TEST_PROTOCOL_SOURCES ${code} ${header})
endforeach()

add_executable(tilanux-ui-wayland-tests
    wayland/ConnectionTest.cpp
    wayland/DataDeviceTest.cpp
    wayland/MainMenuTest.cpp
    wayland/OutputTest.cpp
    wayland/SeatTest.cpp
    wayland/SelectionTest.cpp
    wayland/StatusItemTest.cpp
    wayland/WindowHintsTest.cpp
    ${TEST_PROTOCOL_SOURCES}
)
target_include_directories(tilanux-ui-wayland-tests PRIVATE ${TEST_PROTOCOL_DIR})
target_link_libraries(tilanux-ui-wayland-tests PRIVATE tilanux-ui GTest::gtest_main
    PkgConfig::WaylandServer PkgConfig::WaylandClient PkgConfig::Xkbcommon Threads::Threads)

gtest_discover_tests(tilanux-ui-wayland-tests PROPERTIES FIXTURES_REQUIRED isolation)

# The SDK header layout: an installation holds exactly the listed headers.
add_test(NAME tilanux-ui-installed-headers
    COMMAND ${CMAKE_TEST_LAUNCHER} ${CMAKE_COMMAND} -DBINARY_DIR=${CMAKE_BINARY_DIR}
        -DPREFIX=${CMAKE_CURRENT_BINARY_DIR}/installed-headers
        -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/data/installed-headers.txt
        -P ${CMAKE_CURRENT_SOURCE_DIR}/InstalledHeaders.cmake)
set_tests_properties(tilanux-ui-installed-headers PROPERTIES FIXTURES_REQUIRED isolation)
# The last test fails when a test left a process behind or ran outside the
# launcher; ctest runs it after every other test, also when only some are
# chosen.
add_test(NAME isolation-start COMMAND ${TILANUX_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/isolate.py
    --start ${TILANUX_TEST_RECORD})
add_test(NAME isolation-check
    COMMAND ${TILANUX_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/isolate.py --check ${TILANUX_TEST_RECORD}/writes.log
        --since ${TILANUX_TEST_RECORD}/since --ctest ${CMAKE_CTEST_COMMAND} ${CMAKE_BINARY_DIR})
set_tests_properties(isolation-start PROPERTIES FIXTURES_SETUP isolation)
set_tests_properties(isolation-check PROPERTIES FIXTURES_CLEANUP isolation)
