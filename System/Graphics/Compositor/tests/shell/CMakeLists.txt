function(tilanux_add_shell_test name source)
    add_executable(${name} ${source} ${PROJECT_SOURCE_DIR}/tests/GTestToolkitMain.cpp)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/tests)
    target_link_libraries(${name} PRIVATE GTest::gtest tilanux-runtime tilanux-test-loop
        ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

tilanux_add_shell_test(shell_common_test ShellCommonTest.cpp tilanux-shell-application-tracking
    tilanux-shell-file-theme-icon tilanux-toolkit-host)
tilanux_add_shell_test(notification_service_test NotificationServiceTest.cpp tilanux-shell-notifications)
tilanux_add_shell_test(menubar_test MenuBarTest.cpp tilanux-shell-menu-bar-model)
tilanux_add_shell_test(dock_test DockTest.cpp tilanux-shell-dock)
tilanux_add_shell_test(dock_magnification_test DockMagnificationTest.cpp tilanux-shell-dock-view)
tilanux_add_shell_test(launchpad_test LaunchpadTest.cpp tilanux-shell-launchpad)
tilanux_add_shell_test(clipboard_history_test ClipboardHistoryTest.cpp tilanux-shell-clipboard)
tilanux_add_shell_test(wm_task_windows_test WmTaskWindowsTest.cpp tilanux-shell-application-tracking)
tilanux_add_shell_test(shell_components_test ShellComponentsTest.cpp tilanux-shell-on-screen-display
    tilanux-shell-dock-view)
target_compile_definitions(shell_components_test PRIVATE TILANUX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
tilanux_add_shell_test(clipboard_picker_test ClipboardPickerTest.cpp tilanux-shell-clipboard-picker)
tilanux_add_shell_test(not_responding_test NotRespondingTest.cpp tilanux-shell-not-responding)
tilanux_add_shell_test(screenshot_test ScreenshotTest.cpp tilanux-shell-screen-capture)
target_compile_definitions(screenshot_test PRIVATE TILANUX_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    SCREENSHOT_EXECUTABLE="$<TARGET_FILE:tilanux-screenshot>")
add_dependencies(screenshot_test tilanux-screenshot)
# Its fake services answer through sd-bus fallback handlers.
pkg_check_modules(Libsystemd REQUIRED IMPORTED_TARGET libsystemd)
tilanux_add_shell_test(secret_prompts_test SecretPromptsTest.cpp tilanux-shell-authorization-prompts
    PkgConfig::Libsystemd)
tilanux_add_shell_test(notification_view_test NotificationViewTest.cpp tilanux-shell-notifications-view)
target_compile_definitions(notification_view_test PRIVATE TILANUX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
tilanux_add_shell_test(launchpad_window_test LaunchpadWindowTest.cpp tilanux-shell-launchpad-view)
tilanux_add_shell_test(wallpaper_test WallpaperTest.cpp tilanux-shell-wallpaper)
tilanux_add_shell_test(controlcenter_test ControlCenterTest.cpp tilanux-shell-control-center tilanux-shell-menu-bar)
target_compile_definitions(controlcenter_test PRIVATE TILANUX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
tilanux_add_shell_test(menubar_view_test MenuBarViewTest.cpp tilanux-shell-menu-bar)
target_compile_definitions(menubar_view_test PRIVATE TILANUX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
tilanux_add_shell_test(app_menus_test AppMenusTest.cpp tilanux-shell-app-menus)
