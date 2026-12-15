# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(video-player-backend-tests
    Main.cpp
    BackendTest.cpp
    MprisTest.cpp
)
target_link_libraries(video-player-backend-tests PRIVATE player-backend GTest::gtest)
# The ScreenSaver cases each own org.freedesktop.ScreenSaver on the shared
# session bus.
gtest_discover_tests(video-player-backend-tests PROPERTIES RESOURCE_LOCK video-player-screensaver)

# Real playback through libmpv on clips ffmpeg makes for the test.
add_executable(video-player-media-tests
    Main.cpp
    MediaTest.cpp
)
target_link_libraries(video-player-media-tests PRIVATE player-backend GTest::gtest)
gtest_discover_tests(video-player-media-tests DISCOVERY_TIMEOUT 30 PROPERTIES TIMEOUT 120)

add_executable(video-player-capture Capture.cpp)
target_link_libraries(video-player-capture PRIVATE player-ui)

add_executable(video-player-ui-tests UITest.cpp)
target_link_libraries(video-player-ui-tests PRIVATE player-ui GTest::gtest)
gtest_discover_tests(video-player-ui-tests DISCOVERY_TIMEOUT 60 PROPERTIES TIMEOUT 180)
