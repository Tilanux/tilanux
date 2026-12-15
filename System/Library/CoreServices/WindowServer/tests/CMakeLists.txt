find_package(GTest)
if(NOT GTest_FOUND)
    message(FATAL_ERROR "BUILD_TESTING=ON needs GoogleTest (Debian: libgtest-dev)")
endif()
pkg_check_modules(WaylandClient REQUIRED IMPORTED_TARGET wayland-client)

add_library(tilanux-test-loop STATIC loop_test_util.cpp)
target_link_libraries(tilanux-test-loop PUBLIC tilanux-core)

# tilanux_add_test(name libraries...)
function(tilanux_add_test name)
    add_executable(${name} ${name}.cpp gtest_toolkit_main.cpp)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(${name} PRIVATE GTest::gtest tilanux-core tilanux-test-loop
        ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

tilanux_add_test(main_loop_test tilanux-toolkit-host)
tilanux_add_test(core_test)
target_sources(core_test PRIVATE ${PROJECT_SOURCE_DIR}/src/core/compositor_options.cpp)
target_compile_definitions(core_test PRIVATE
    TILANUX_PORTAL_BACKEND="${CMAKE_INSTALL_FULL_LIBEXECDIR}/xdg-desktop-portal-tilanux"
    TILANUX_SCREEN_RECORDER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-screenrecorder"
    TILANUX_BINDIR="${CMAKE_INSTALL_FULL_BINDIR}")

tilanux_add_test(image_capture_test tilanux-compositor-core tilanux-session PkgConfig::WaylandClient)
tilanux_add_test(serial_tracker_test tilanux-wayland)
tilanux_add_test(client_tracker_test tilanux-wayland)
tilanux_add_test(wayland_server_test tilanux-wayland PkgConfig::WaylandClient)
tilanux_add_test(scene_test tilanux-scene)
tilanux_add_test(shm_pool_test tilanux-compositor-core)
tilanux_add_test(buffer_test tilanux-compositor-core)
tilanux_add_test(surface_test tilanux-compositor-core)
tilanux_add_test(wayland_protocol_test tilanux-compositor-core tilanux-wayland-dmabuf
    PkgConfig::WaylandClient)
tilanux_add_test(xkb_tracker_test tilanux-input)
tilanux_add_test(key_translator_test tilanux-input)
tilanux_add_test(input_test tilanux-input)
tilanux_add_test(vt_switch_test tilanux-input)
tilanux_add_test(computer_control_test tilanux-computer-control)
tilanux_add_test(remembered_apps_test tilanux-computer-control)
tilanux_add_test(touch_test tilanux-input)
foreach(test pointer_acceleration_test touchpad_click_test)
    add_executable(${test} ${test}.cpp)
    target_link_libraries(${test} PRIVATE tilanux-mouse-settings GTest::gtest_main)
    add_test(NAME ${test} COMMAND ${test})
endforeach()
add_executable(mouse_settings_test mouse_settings_test.cpp)
target_include_directories(mouse_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mouse_settings_test PRIVATE tilanux-mouse-settings GTest::gtest_main)
add_test(NAME mouse_settings_test COMMAND mouse_settings_test)
add_executable(touchpad_settings_test touchpad_settings_test.cpp)
target_include_directories(touchpad_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(touchpad_settings_test PRIVATE tilanux-mouse-settings GTest::gtest_main)
add_test(NAME touchpad_settings_test COMMAND touchpad_settings_test)
add_executable(touchscreen_settings_test touchscreen_settings_test.cpp)
target_include_directories(touchscreen_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(touchscreen_settings_test PRIVATE tilanux-mouse-settings GTest::gtest_main)
add_test(NAME touchscreen_settings_test COMMAND touchscreen_settings_test)
add_executable(keyboard_settings_test keyboard_settings_test.cpp)
target_include_directories(keyboard_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(keyboard_settings_test PRIVATE tilanux-keyboard-settings GTest::gtest_main)
add_test(NAME keyboard_settings_test COMMAND keyboard_settings_test)
tilanux_add_test(drm_selection_test tilanux-backend)
tilanux_add_test(drm_properties_test tilanux-backend)
tilanux_add_test(drm_configuration_planner_test tilanux-fake-drm)
tilanux_add_test(drm_multi_device_planner_test tilanux-backend)
tilanux_add_test(drm_hotplug_monitor_test tilanux-backend)
tilanux_add_test(gpu_boost_policy_test tilanux-backend)
tilanux_add_test(libseat_session_test tilanux-backend)

add_executable(tilanux-shm-demo manual/shm_client.cpp)
target_link_libraries(tilanux-shm-demo PRIVATE PkgConfig::WaylandClient)

tilanux_add_test(sub_surface_test tilanux-compositor-core)
tilanux_add_test(wm_test tilanux-wm)
tilanux_add_test(subsurface_output_protocol_test tilanux-compositor-core PkgConfig::WaylandClient)
tilanux_add_test(seat_protocol_test tilanux-wayland-input tilanux-wm
    PkgConfig::WaylandClient PkgConfig::Xkbcommon)
tilanux_add_test(xdg_positioner_test tilanux-wayland-shell)
tilanux_add_test(shell_surface_test tilanux-decoration)
tilanux_add_test(shell_surface_crossfade_test tilanux-decoration)
tilanux_add_test(shell_surface_multi_display_test tilanux-decoration)
tilanux_add_test(shell_surface_popup_test tilanux-decoration)
tilanux_add_test(shell_surface_shadow_test tilanux-decoration)
tilanux_add_test(decoration_test tilanux-decoration)
tilanux_add_test(text_test tilanux-decoration PkgConfig::TitleText)
tilanux_add_test(xdg_shell_protocol_test tilanux-wayland-shell tilanux-wayland-input
    tilanux-wayland-private-shell PkgConfig::WaylandClient)
tilanux_add_test(status_item_protocol_test tilanux-wayland-shell tilanux-wayland-input
    PkgConfig::WaylandClient)
tilanux_add_test(main_menu_protocol_test tilanux-wayland-shell tilanux-wayland-input
    PkgConfig::WaylandClient)
tilanux_add_test(gtk_shell_protocol_test tilanux-wayland-shell PkgConfig::WaylandClient)
tilanux_add_test(protocol_binding_test tilanux-wayland-globals PkgConfig::WaylandClient)
set_tests_properties(protocol_binding_test PROPERTIES TIMEOUT 60)
# TILANUX_LIBFUZZER needs clang.
option(TILANUX_LIBFUZZER "Build protocol_fuzzer for libFuzzer" OFF)
add_executable(protocol_fuzzer protocol_fuzzer.cpp)
target_include_directories(protocol_fuzzer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(protocol_fuzzer PRIVATE tilanux-wayland-globals PkgConfig::WaylandClient)
if(TILANUX_LIBFUZZER)
    target_compile_definitions(protocol_fuzzer PRIVATE TILANUX_LIBFUZZER)
    target_compile_options(protocol_fuzzer PRIVATE -fsanitize=fuzzer,address)
    target_link_options(protocol_fuzzer PRIVATE -fsanitize=fuzzer,address)
else()
    add_test(NAME protocol_fuzzer COMMAND protocol_fuzzer)
    set_tests_properties(protocol_fuzzer PROPERTIES TIMEOUT 300)
endif()
tilanux_add_test(xdg_foreign_protocol_test tilanux-wayland-shell tilanux-wayland-input
    PkgConfig::WaylandClient)
tilanux_add_test(xdg_toplevel_drag_protocol_test tilanux-wayland-shell tilanux-wayland-input
    PkgConfig::WaylandClient)
tilanux_add_test(foreign_toplevel_list_test tilanux-wayland-private-shell tilanux-input
    tilanux-compositor-core PkgConfig::WaylandClient)
tilanux_add_test(private_shell_protocol_test tilanux-wayland-private-shell
    tilanux-wayland-shell tilanux-wayland-input PkgConfig::WaylandClient)
tilanux_add_test(work_area_test tilanux-wm)
tilanux_add_test(dock_layout_test tilanux-wm)
tilanux_add_test(session_lock_test tilanux-session tilanux-wm tilanux-scene tilanux-decoration)
tilanux_add_test(accelerator_test tilanux-accelerators tilanux-session tilanux-wm
    tilanux-scene)
tilanux_add_test(xdg_decoration_protocol_test tilanux-wayland-shell tilanux-wayland-input
    tilanux-decoration PkgConfig::WaylandClient)
add_executable(tilanux-subsurface-demo manual/subsurface_client.cpp)
target_link_libraries(tilanux-subsurface-demo PRIVATE PkgConfig::WaylandClient)

add_executable(tilanux-xdg-demo manual/xdg_client.cpp)
target_link_libraries(tilanux-xdg-demo PRIVATE PkgConfig::WaylandClient tilanux-protocols)

add_executable(tilanux-decoration-demo manual/decoration_client.cpp)
target_link_libraries(tilanux-decoration-demo
    PRIVATE PkgConfig::WaylandClient tilanux-protocols)

add_executable(tilanux-shell-session-launcher manual/shell_session_launcher.cpp)

add_executable(tilanux-input-demo manual/input_client.cpp)
target_link_libraries(tilanux-input-demo PRIVATE PkgConfig::WaylandClient PkgConfig::Xkbcommon)
target_compile_definitions(subsurface_output_protocol_test PRIVATE
    SUBSURFACE_DEMO_PATH="$<TARGET_FILE:tilanux-subsurface-demo>")
add_dependencies(subsurface_output_protocol_test tilanux-subsurface-demo)

tilanux_add_test(output_scheduler_test tilanux-output-scheduler tilanux-compositor-core tilanux-decoration)

tilanux_add_test(clipboard_protocol_test tilanux-wayland-input PkgConfig::WaylandClient)
set_tests_properties(clipboard_protocol_test PROPERTIES TIMEOUT 30)

tilanux_add_test(selection_test tilanux-input)

tilanux_add_test(dmabuf_test tilanux-wayland-dmabuf tilanux-compositor-core
    PkgConfig::WaylandClient PkgConfig::Libdrm)

tilanux_add_test(shadow_test tilanux-decoration)
tilanux_add_test(shadow_controller_test tilanux-decoration)
tilanux_add_test(shadow_pixel_test tilanux-decoration tilanux-render)
set_tests_properties(shadow_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

tilanux_add_test(motion_test tilanux-scene)
tilanux_add_test(window_animation_test tilanux-scene)
tilanux_add_test(screen_transition_node_test tilanux-scene)
tilanux_add_test(desk_switch_node_test tilanux-scene)
tilanux_add_test(desks_test tilanux-wm)
tilanux_add_test(overview_layout_test tilanux-wm)
tilanux_add_test(overview_node_test tilanux-scene)
tilanux_add_test(overview_test tilanux-wm)
tilanux_add_test(show_desktop_test tilanux-wm)
tilanux_add_test(hot_corner_test tilanux-accelerators)
tilanux_add_test(menu_shortcut_test tilanux-accelerators)

tilanux_add_test(cursor_test tilanux-cursor)
tilanux_add_test(output_cursor_router_test tilanux-cursor)

tilanux_add_test(overlay_candidate_test tilanux-scene)
tilanux_add_test(plane_assignment_test tilanux-backend PkgConfig::Libdrm)
tilanux_add_test(sync_fence_test tilanux-sync tilanux-compositor-core)
tilanux_add_test(commit_readiness_test tilanux-sync tilanux-compositor-core)

add_library(tilanux-fake-drm STATIC fake_drm_device.cpp fake_drm_device.h)
target_include_directories(tilanux-fake-drm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tilanux-fake-drm PUBLIC tilanux-backend PkgConfig::Libdrm)

tilanux_add_test(scanout_test tilanux-fake-drm tilanux-compositor-core)
tilanux_add_test(hardware_cursor_test tilanux-fake-drm tilanux-cursor tilanux-session)

tilanux_add_test(window_hints_protocol_test tilanux-wayland-shell PkgConfig::WaylandClient)
tilanux_add_test(surface_blur_protocol_test tilanux-wayland-shell PkgConfig::WaylandClient)

tilanux_add_test(dnd_protocol_test tilanux-cursor tilanux-wayland-input
    tilanux-wayland-private-shell PkgConfig::WaylandClient)

tilanux_add_test(data_control_protocol_test tilanux-wayland-input tilanux-wayland-private-shell
    tilanux-wayland-shell PkgConfig::WaylandClient)

tilanux_add_test(dnd_toolkit_test tilanux-wayland-input tilanux-wayland-shell PkgConfig::WaylandClient)
target_compile_definitions(dnd_toolkit_test PRIVATE GTK_DND_CLIENT="${CMAKE_CURRENT_SOURCE_DIR}/dnd/gtk_client.py")
set_tests_properties(dnd_toolkit_test PROPERTIES TIMEOUT 70)

set_tests_properties(private_shell_protocol_test PROPERTIES TIMEOUT 60)

tilanux_add_test(viewporter_test tilanux-compositor-core)
tilanux_add_test(viewporter_protocol_test tilanux-compositor-core PkgConfig::WaylandClient)
set_tests_properties(viewporter_protocol_test PROPERTIES TIMEOUT 30)
tilanux_add_test(viewporter_pixel_test tilanux-compositor-core tilanux-input tilanux-render
    PkgConfig::Gbm PkgConfig::Libdrm)
set_tests_properties(viewporter_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

tilanux_add_test(fractional_scale_protocol_test tilanux-compositor-core PkgConfig::WaylandClient)
set_tests_properties(fractional_scale_protocol_test PROPERTIES TIMEOUT 30)

tilanux_add_test(fractional_scale_pixel_test tilanux-compositor-core tilanux-render)
set_tests_properties(fractional_scale_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

tilanux_add_test(output_scale_test tilanux-input)
tilanux_add_test(display_types_test tilanux-display)
tilanux_add_test(edid_test tilanux-display)
tilanux_add_test(display_preferences_test tilanux-display)
tilanux_add_test(recommended_scale_test tilanux-display)
tilanux_add_test(display_transform_test tilanux-display)
tilanux_add_test(mirror_transform_test tilanux-display)
tilanux_add_test(display_layout_test tilanux-display)
tilanux_add_test(chromeos_display_layout_test tilanux-display)
tilanux_add_test(display_configuration_validator_test tilanux-display)
tilanux_add_test(display_manager_test tilanux-display)
tilanux_add_test(native_display_delegate_test tilanux-display)
target_sources(native_display_delegate_test PRIVATE
    fake_native_display_delegate.cpp fake_native_display_delegate.h)
tilanux_add_test(display_configuration_controller_test tilanux-display)
target_sources(display_configuration_controller_test PRIVATE
    fake_native_display_delegate.cpp fake_native_display_delegate.h)
tilanux_add_test(night_light_test tilanux-display)
tilanux_add_test(display_config_service_test tilanux-display-ipc)
target_sources(display_config_service_test PRIVATE
    fake_native_display_delegate.cpp fake_native_display_delegate.h)

tilanux_add_test(presentation_test tilanux-compositor-core)
tilanux_add_test(presentation_protocol_test tilanux-compositor-core PkgConfig::WaylandClient)
add_executable(tilanux-presentation-client manual/presentation_client.cpp)
target_link_libraries(tilanux-presentation-client PRIVATE tilanux-protocols PkgConfig::WaylandClient)

tilanux_add_test(drm_output_test tilanux-backend tilanux-compositor-core PkgConfig::WaylandClient)
target_sources(drm_output_test PRIVATE fake_drm_device.cpp)
set_tests_properties(drm_output_test PROPERTIES TIMEOUT 60 ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

tilanux_add_test(window_visual_test tilanux-decoration)
tilanux_add_test(window_visual_pixel_test tilanux-decoration tilanux-render)
set_tests_properties(window_visual_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
add_executable(toolkit-resize-client visuals/toolkit_client.cpp)
target_link_libraries(toolkit-resize-client PRIVATE Tilanux::UI)
# The GTK clients activate portal and gvfs services on the session bus.
tilanux_add_test(window_visual_toolkit_test tilanux-wayland-input tilanux-wayland-shell
    tilanux-decoration tilanux-render PkgConfig::WaylandClient)
target_compile_definitions(window_visual_toolkit_test PRIVATE
    TOOLKIT_RESIZE_CLIENT="$<TARGET_FILE:toolkit-resize-client>"
    ELECTRON_VISUAL_CLIENT="${CMAKE_CURRENT_SOURCE_DIR}/visuals/electron_client.js")
add_dependencies(window_visual_toolkit_test toolkit-resize-client)
set_tests_properties(window_visual_toolkit_test PROPERTIES TIMEOUT 70
    ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

if(TILANUX_ENABLE_XWAYLAND)
    tilanux_add_test(xwayland_test tilanux-xwayland tilanux-wayland-shell tilanux-wayland-input tilanux-render tilanux-decoration PkgConfig::WaylandClient)
    add_executable(xwayland-startup-fault manual/xwayland_startup_fault.cpp)
    target_compile_definitions(xwayland_test PRIVATE XWAYLAND_FAULT_PATH="$<TARGET_FILE:xwayland-startup-fault>")
    add_executable(x11-test-client xwayland/x11_client.cpp)
    target_link_libraries(x11-test-client PRIVATE PkgConfig::Xcb)
    target_compile_definitions(xwayland_test PRIVATE X11_TEST_CLIENT="$<TARGET_FILE:x11-test-client>"
        GTK_DND_CLIENT="${CMAKE_CURRENT_SOURCE_DIR}/dnd/gtk_client.py")
    add_dependencies(xwayland_test xwayland-startup-fault x11-test-client)
    set_tests_properties(xwayland_test PROPERTIES TIMEOUT 90 ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
endif()

tilanux_add_test(display_runtime_test tilanux-display-runtime tilanux-session)

tilanux_add_test(capture_pixel_test tilanux-render)
tilanux_add_test(render_internals_test tilanux-render PkgConfig::Gbm PkgConfig::Libdrm)
set_tests_properties(render_internals_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
set_tests_properties(capture_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(desk_switch_pixel_test tilanux-scene tilanux-render)
set_tests_properties(desk_switch_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(overview_pixel_test tilanux-scene tilanux-render)
set_tests_properties(overview_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(wallpaper_pixel_test tilanux-scene tilanux-render)
set_tests_properties(wallpaper_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
set_tests_properties(image_capture_test PROPERTIES TIMEOUT 15)


tilanux_add_test(damage_test tilanux-compositor-core)
tilanux_add_test(damage_pixel_test tilanux-scene tilanux-render)
set_tests_properties(damage_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(damage_gbm_test tilanux-scene tilanux-render PkgConfig::Gbm)
tilanux_add_test(dmabuf_format_gbm_test tilanux-render PkgConfig::Gbm)
tilanux_add_test(capture_dmabuf_gbm_test tilanux-render PkgConfig::Gbm PkgConfig::Libdrm)

tilanux_add_test(idle_notify_protocol_test tilanux-wayland-input PkgConfig::WaylandClient)

tilanux_add_test(auth_controller_test tilanux-auth)
tilanux_add_test(switcher_view_test tilanux-switcher)
tilanux_add_test(shell_test tilanux-shell tilanux-computer-control tilanux-session
    tilanux-wayland-input)
target_sources(shell_test PRIVATE ${PROJECT_SOURCE_DIR}/src/core/computer_control_environment.cpp)
tilanux_add_test(shell_gpu_pixel_test tilanux-shell tilanux-render)
set_tests_properties(shell_gpu_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
add_executable(tilanux-shell-memory-bench manual/shell_memory_bench.cpp)
target_include_directories(tilanux-shell-memory-bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tilanux-shell-memory-bench PRIVATE tilanux-shell-osd tilanux-shell-dock-view
    tilanux-shell-wallpaper tilanux-shell-launchpad-view tilanux-shell-notification-view tilanux-shell-notification
    tilanux-shell-screenshot
    tilanux-decoration tilanux-render tilanux-test-loop)
tilanux_add_test(panel_gpu_pixel_test tilanux-auth tilanux-render)
target_include_directories(panel_gpu_pixel_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
set_tests_properties(panel_gpu_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(switcher_gpu_pixel_test tilanux-switcher tilanux-render)
set_tests_properties(switcher_gpu_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(auth_ui_test tilanux-auth)
target_compile_definitions(auth_ui_test PRIVATE TILANUX_PO_DIR="${PROJECT_SOURCE_DIR}/po")
tilanux_add_test(greetd_backend_test tilanux-auth)
tilanux_add_test(screen_saver_service_test tilanux-session)
tilanux_add_test(applications_service_test tilanux-session)

tilanux_add_test(window_debug_service_test tilanux-session)

tilanux_add_test(sleep_lock_test tilanux-session)

tilanux_add_test(power_button_test tilanux-session)

tilanux_add_test(input_method_protocol_test tilanux-wayland-input PkgConfig::WaylandClient)
set_tests_properties(input_method_protocol_test PROPERTIES TIMEOUT 45)

add_executable(input_method_settings_test input_method_settings_test.cpp)
target_include_directories(input_method_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(input_method_settings_test PRIVATE tilanux-input-method-settings
    GTest::gtest_main)
add_test(NAME input_method_settings_test COMMAND input_method_settings_test)

add_executable(input_method_launched_client input_method/launched_client.cpp)
target_link_libraries(input_method_launched_client PRIVATE PkgConfig::WaylandClient)
tilanux_add_test(input_method_launcher_test tilanux-wayland-input
    tilanux-wayland-private-shell PkgConfig::WaylandClient)
target_compile_definitions(input_method_launcher_test PRIVATE
    TILANUX_LAUNCHED_CLIENT="$<TARGET_FILE:input_method_launched_client>")
add_dependencies(input_method_launcher_test input_method_launched_client)
set_tests_properties(input_method_launcher_test PROPERTIES TIMEOUT 60)

# Sanitizer builds need a scale of about 5.
set(TILANUX_TEST_TIMEOUT_SCALE 1 CACHE STRING "Multiplier for every test's TIMEOUT")
if(NOT TILANUX_TEST_TIMEOUT_SCALE EQUAL 1)
    get_directory_property(tilanux_all_tests TESTS)
    foreach(test ${tilanux_all_tests})
        get_test_property(${test} TIMEOUT timeout)
        if(timeout AND NOT timeout STREQUAL "NOTFOUND")
            math(EXPR scaled "${timeout} * ${TILANUX_TEST_TIMEOUT_SCALE}")
            set_tests_properties(${test} PROPERTIES TIMEOUT ${scaled})
        endif()
    endforeach()
endif()

add_subdirectory(shell)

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
foreach(directory ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/shell)
    get_property(tests DIRECTORY ${directory} PROPERTY TESTS)
    list(REMOVE_ITEM tests isolation-start isolation-check)
    set_property(TEST ${tests} DIRECTORY ${directory} APPEND PROPERTY FIXTURES_REQUIRED isolation)
endforeach()

# The motion wallpaper engine: its timeline and policy, its lifecycle with a
# stand-in decoder, its wire protocol, and the helper's profile check on the
# curated collection.
tilanux_add_test(motion_playback_test tilanux-shell-wallpaper)
tilanux_add_test(motion_wallpaper_test tilanux-shell-wallpaper)
tilanux_add_test(motion_protocol_test tilanux-motion-protocol)
target_compile_definitions(motion_protocol_test PRIVATE
    TILANUX_TEST_MOTION_DECODER="$<TARGET_FILE:tilanux-motion-decoder>"
    TILANUX_TEST_MOTION_ASSETS="${PROJECT_SOURCE_DIR}/../../Resources/Wallpapers/sources/motion")
add_dependencies(motion_protocol_test tilanux-motion-decoder)
# The helper's allocation answer, caps and plane extraction against GStreamer
# itself, and the hardware path end to end where a GPU is given.
tilanux_add_test(motion_pipeline_test tilanux-motion-pipeline)
tilanux_add_test(motion_hardware_test tilanux-shell-wallpaper tilanux-render PkgConfig::Gbm)
target_compile_definitions(motion_hardware_test PRIVATE
    TILANUX_TEST_MOTION_DECODER="$<TARGET_FILE:tilanux-motion-decoder>"
    TILANUX_TEST_MOTION_ASSETS="${PROJECT_SOURCE_DIR}/../../Resources/Wallpapers/sources/motion")
add_dependencies(motion_hardware_test tilanux-motion-decoder)
