# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

find_package(GTest)
if(NOT GTest_FOUND)
    message(FATAL_ERROR "BUILD_TESTING=ON needs GoogleTest (Debian: libgtest-dev)")
endif()
pkg_check_modules(WaylandClient REQUIRED IMPORTED_TARGET wayland-client)

add_library(tilanux-test-loop STATIC LoopTestUtil.cpp)
target_link_libraries(tilanux-test-loop PUBLIC tilanux-runtime)

# tilanux_add_test(name libraries...)
function(tilanux_add_test name source)
    add_executable(${name} ${source} GTestToolkitMain.cpp)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(${name} PRIVATE GTest::gtest tilanux-runtime tilanux-test-loop
        ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

tilanux_add_test(main_loop_test MainLoopTest.cpp tilanux-toolkit-host)
tilanux_add_test(core_test CoreTest.cpp)
target_sources(core_test PRIVATE ${PROJECT_SOURCE_DIR}/src/CompositorOptions.cpp)
target_compile_definitions(core_test PRIVATE
    TILANUX_PORTAL_BACKEND="${CMAKE_INSTALL_FULL_LIBEXECDIR}/xdg-desktop-portal-tilanux"
    TILANUX_SCREEN_RECORDER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-screenrecorder"
    TILANUX_BINDIR="${CMAKE_INSTALL_FULL_BINDIR}")

tilanux_add_test(image_capture_test ImageCaptureTest.cpp tilanux-compositor-core tilanux-session PkgConfig::WaylandClient)
tilanux_add_test(serial_tracker_test SerialTrackerTest.cpp tilanux-wayland)
tilanux_add_test(client_tracker_test ClientTrackerTest.cpp tilanux-wayland)
tilanux_add_test(wayland_server_test WaylandServerTest.cpp tilanux-wayland PkgConfig::WaylandClient)
tilanux_add_test(scene_test SceneTest.cpp tilanux-scene)
tilanux_add_test(shm_pool_test ShmPoolTest.cpp tilanux-compositor-core)
tilanux_add_test(buffer_test BufferTest.cpp tilanux-compositor-core)
tilanux_add_test(surface_test SurfaceTest.cpp tilanux-compositor-core)
tilanux_add_test(wayland_protocol_test WaylandProtocolTest.cpp tilanux-compositor-core tilanux-wayland-dmabuf
    PkgConfig::WaylandClient)
tilanux_add_test(xkb_tracker_test XkbTrackerTest.cpp tilanux-input)
tilanux_add_test(key_translator_test KeyTranslatorTest.cpp tilanux-input)
tilanux_add_test(input_test InputTest.cpp tilanux-input)
tilanux_add_test(vt_switch_test VtSwitchTest.cpp tilanux-input)
tilanux_add_test(computer_control_test ComputerControlTest.cpp tilanux-computer-control)
tilanux_add_test(remembered_apps_test RememberedAppsTest.cpp tilanux-computer-control)
tilanux_add_test(touch_test TouchTest.cpp tilanux-input)
foreach(test pointer_acceleration_test touchpad_click_test)
    set(pointer_acceleration_test_source PointerAccelerationTest.cpp)
    set(touchpad_click_test_source TouchpadClickTest.cpp)
    add_executable(${test} ${${test}_source})
    target_link_libraries(${test} PRIVATE tilanux-mouse-settings GTest::gtest_main)
    add_test(NAME ${test} COMMAND ${test})
endforeach()
add_executable(mouse_settings_test MouseSettingsTest.cpp)
target_include_directories(mouse_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mouse_settings_test PRIVATE tilanux-mouse-settings GTest::gtest_main)
add_test(NAME mouse_settings_test COMMAND mouse_settings_test)
add_executable(touchpad_settings_test TouchpadSettingsTest.cpp)
target_include_directories(touchpad_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(touchpad_settings_test PRIVATE tilanux-mouse-settings GTest::gtest_main)
add_test(NAME touchpad_settings_test COMMAND touchpad_settings_test)
add_executable(touchscreen_settings_test TouchscreenSettingsTest.cpp)
target_include_directories(touchscreen_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(touchscreen_settings_test PRIVATE tilanux-mouse-settings GTest::gtest_main)
add_test(NAME touchscreen_settings_test COMMAND touchscreen_settings_test)
add_executable(keyboard_settings_test KeyboardSettingsTest.cpp)
target_include_directories(keyboard_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(keyboard_settings_test PRIVATE tilanux-keyboard-settings GTest::gtest_main)
add_test(NAME keyboard_settings_test COMMAND keyboard_settings_test)
tilanux_add_test(drm_selection_test DRMSelectionTest.cpp tilanux-backend)
tilanux_add_test(drm_properties_test DRMPropertiesTest.cpp tilanux-backend)
tilanux_add_test(drm_configuration_planner_test DRMConfigurationPlannerTest.cpp tilanux-fake-drm)
tilanux_add_test(drm_multi_device_planner_test DRMMultiDevicePlannerTest.cpp tilanux-backend)
tilanux_add_test(drm_hotplug_monitor_test DRMHotplugMonitorTest.cpp tilanux-backend)
tilanux_add_test(gpu_boost_policy_test GPUBoostPolicyTest.cpp tilanux-backend)
tilanux_add_test(libseat_session_test LibseatSessionTest.cpp tilanux-backend)

add_executable(tilanux-shm-demo manual/ShmClient.cpp)
target_link_libraries(tilanux-shm-demo PRIVATE PkgConfig::WaylandClient)

tilanux_add_test(sub_surface_test SubSurfaceTest.cpp tilanux-compositor-core)
tilanux_add_test(wm_test WmTest.cpp tilanux-wm)
tilanux_add_test(subsurface_output_protocol_test SubsurfaceOutputProtocolTest.cpp tilanux-compositor-core PkgConfig::WaylandClient)
tilanux_add_test(seat_protocol_test SeatProtocolTest.cpp tilanux-wayland-input tilanux-wm
    PkgConfig::WaylandClient PkgConfig::Xkbcommon)
tilanux_add_test(xdg_positioner_test XdgPositionerTest.cpp tilanux-wayland-shell)
tilanux_add_test(shell_surface_test ShellSurfaceTest.cpp tilanux-decoration)
tilanux_add_test(shell_surface_crossfade_test ShellSurfaceCrossfadeTest.cpp tilanux-decoration)
tilanux_add_test(shell_surface_multi_display_test ShellSurfaceMultiDisplayTest.cpp tilanux-decoration)
tilanux_add_test(shell_surface_popup_test ShellSurfacePopupTest.cpp tilanux-decoration)
tilanux_add_test(shell_surface_shadow_test ShellSurfaceShadowTest.cpp tilanux-decoration)
tilanux_add_test(decoration_test DecorationTest.cpp tilanux-decoration)
tilanux_add_test(text_test TextTest.cpp tilanux-decoration PkgConfig::TitleText)
tilanux_add_test(xdg_shell_protocol_test XdgShellProtocolTest.cpp tilanux-wayland-shell tilanux-wayland-input
    tilanux-wayland-private-shell PkgConfig::WaylandClient)
tilanux_add_test(status_item_protocol_test StatusItemProtocolTest.cpp tilanux-wayland-shell tilanux-wayland-input
    PkgConfig::WaylandClient)
tilanux_add_test(main_menu_protocol_test MainMenuProtocolTest.cpp tilanux-wayland-shell tilanux-wayland-input
    PkgConfig::WaylandClient)
tilanux_add_test(gtk_shell_protocol_test GtkShellProtocolTest.cpp tilanux-wayland-shell PkgConfig::WaylandClient)
tilanux_add_test(protocol_binding_test ProtocolBindingTest.cpp tilanux-wayland-globals PkgConfig::WaylandClient)
set_tests_properties(protocol_binding_test PROPERTIES TIMEOUT 60)
# TILANUX_LIBFUZZER needs clang.
option(TILANUX_LIBFUZZER "Build protocol_fuzzer for libFuzzer" OFF)
add_executable(protocol_fuzzer ProtocolFuzzer.cpp)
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
tilanux_add_test(xdg_foreign_protocol_test XdgForeignProtocolTest.cpp tilanux-wayland-shell tilanux-wayland-input
    PkgConfig::WaylandClient)
tilanux_add_test(xdg_toplevel_drag_protocol_test XdgToplevelDragProtocolTest.cpp tilanux-wayland-shell tilanux-wayland-input
    PkgConfig::WaylandClient)
tilanux_add_test(foreign_toplevel_list_test ForeignToplevelListTest.cpp tilanux-wayland-private-shell tilanux-input
    tilanux-compositor-core PkgConfig::WaylandClient)
tilanux_add_test(private_shell_protocol_test PrivateShellProtocolTest.cpp tilanux-wayland-private-shell
    tilanux-wayland-shell tilanux-wayland-input PkgConfig::WaylandClient)
tilanux_add_test(work_area_test WorkAreaTest.cpp tilanux-wm)
tilanux_add_test(dock_layout_test DockLayoutTest.cpp tilanux-wm)
tilanux_add_test(session_lock_test SessionLockTest.cpp tilanux-session tilanux-wm tilanux-scene tilanux-decoration)
tilanux_add_test(accelerator_test AcceleratorTest.cpp tilanux-accelerators tilanux-session tilanux-wm
    tilanux-scene)
tilanux_add_test(xdg_decoration_protocol_test XdgDecorationProtocolTest.cpp tilanux-wayland-shell tilanux-wayland-input
    tilanux-decoration PkgConfig::WaylandClient)
add_executable(tilanux-subsurface-demo manual/SubsurfaceClient.cpp)
target_link_libraries(tilanux-subsurface-demo PRIVATE PkgConfig::WaylandClient)

add_executable(tilanux-xdg-demo manual/XdgClient.cpp)
target_link_libraries(tilanux-xdg-demo PRIVATE PkgConfig::WaylandClient tilanux-protocols)

add_executable(tilanux-decoration-demo manual/DecorationClient.cpp)
target_link_libraries(tilanux-decoration-demo
    PRIVATE PkgConfig::WaylandClient tilanux-protocols)

add_executable(tilanux-shell-session-launcher manual/ShellSessionLauncher.cpp)

add_executable(tilanux-input-demo manual/InputClient.cpp)
target_link_libraries(tilanux-input-demo PRIVATE PkgConfig::WaylandClient PkgConfig::Xkbcommon)
target_compile_definitions(subsurface_output_protocol_test PRIVATE
    SUBSURFACE_DEMO_PATH="$<TARGET_FILE:tilanux-subsurface-demo>")
add_dependencies(subsurface_output_protocol_test tilanux-subsurface-demo)

tilanux_add_test(output_scheduler_test OutputSchedulerTest.cpp tilanux-output-scheduler tilanux-compositor-core tilanux-decoration)

tilanux_add_test(clipboard_protocol_test ClipboardProtocolTest.cpp tilanux-wayland-input PkgConfig::WaylandClient)
set_tests_properties(clipboard_protocol_test PROPERTIES TIMEOUT 30)

tilanux_add_test(selection_test SelectionTest.cpp tilanux-input)

tilanux_add_test(dmabuf_test DmaBufTest.cpp tilanux-wayland-dmabuf tilanux-compositor-core
    PkgConfig::WaylandClient PkgConfig::Libdrm)

tilanux_add_test(shadow_test ShadowTest.cpp tilanux-decoration)
tilanux_add_test(shadow_controller_test ShadowControllerTest.cpp tilanux-decoration)
tilanux_add_test(shadow_pixel_test ShadowPixelTest.cpp tilanux-decoration tilanux-render)
set_tests_properties(shadow_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

tilanux_add_test(motion_test MotionTest.cpp tilanux-scene)
tilanux_add_test(window_animation_test WindowAnimationTest.cpp tilanux-scene)
tilanux_add_test(screen_transition_node_test ScreenTransitionNodeTest.cpp tilanux-scene)
tilanux_add_test(desk_switch_node_test DeskSwitchNodeTest.cpp tilanux-scene)
tilanux_add_test(desks_test DesksTest.cpp tilanux-wm)
tilanux_add_test(overview_layout_test OverviewLayoutTest.cpp tilanux-wm)
tilanux_add_test(overview_node_test OverviewNodeTest.cpp tilanux-scene)
tilanux_add_test(overview_test OverviewTest.cpp tilanux-wm)
tilanux_add_test(show_desktop_test ShowDesktopTest.cpp tilanux-wm)
tilanux_add_test(hot_corner_test HotCornerTest.cpp tilanux-accelerators)
tilanux_add_test(menu_shortcut_test MenuShortcutTest.cpp tilanux-accelerators)

tilanux_add_test(cursor_test CursorTest.cpp tilanux-cursor)
tilanux_add_test(output_cursor_router_test OutputCursorRouterTest.cpp tilanux-cursor)

tilanux_add_test(overlay_candidate_test OverlayCandidateTest.cpp tilanux-scene)
tilanux_add_test(plane_assignment_test PlaneAssignmentTest.cpp tilanux-backend PkgConfig::Libdrm)
tilanux_add_test(sync_fence_test SyncFenceTest.cpp tilanux-sync tilanux-compositor-core)
tilanux_add_test(commit_readiness_test CommitReadinessTest.cpp tilanux-sync tilanux-compositor-core)

add_library(tilanux-fake-drm STATIC FakeDRMDevice.cpp FakeDRMDevice.h)
target_include_directories(tilanux-fake-drm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tilanux-fake-drm PUBLIC tilanux-backend PkgConfig::Libdrm)

tilanux_add_test(scanout_test ScanoutTest.cpp tilanux-fake-drm tilanux-compositor-core)
tilanux_add_test(hardware_cursor_test HardwareCursorTest.cpp tilanux-fake-drm tilanux-cursor tilanux-session)

tilanux_add_test(window_hints_protocol_test WindowHintsProtocolTest.cpp tilanux-wayland-shell PkgConfig::WaylandClient)
tilanux_add_test(surface_blur_protocol_test SurfaceBlurProtocolTest.cpp tilanux-wayland-shell PkgConfig::WaylandClient)

tilanux_add_test(dnd_protocol_test DndProtocolTest.cpp tilanux-cursor tilanux-wayland-input
    tilanux-wayland-private-shell PkgConfig::WaylandClient)

tilanux_add_test(data_control_protocol_test DataControlProtocolTest.cpp tilanux-wayland-input tilanux-wayland-private-shell
    tilanux-wayland-shell PkgConfig::WaylandClient)

tilanux_add_test(dnd_toolkit_test DndToolkitTest.cpp tilanux-wayland-input tilanux-wayland-shell PkgConfig::WaylandClient)
target_compile_definitions(dnd_toolkit_test PRIVATE GTK_DND_CLIENT="${CMAKE_CURRENT_SOURCE_DIR}/dnd/gtk_client.py")
set_tests_properties(dnd_toolkit_test PROPERTIES TIMEOUT 70)

set_tests_properties(private_shell_protocol_test PROPERTIES TIMEOUT 60)

tilanux_add_test(viewporter_test ViewporterTest.cpp tilanux-compositor-core)
tilanux_add_test(viewporter_protocol_test ViewporterProtocolTest.cpp tilanux-compositor-core PkgConfig::WaylandClient)
set_tests_properties(viewporter_protocol_test PROPERTIES TIMEOUT 30)
tilanux_add_test(viewporter_pixel_test ViewporterPixelTest.cpp tilanux-compositor-core tilanux-input tilanux-render
    PkgConfig::Gbm PkgConfig::Libdrm)
set_tests_properties(viewporter_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

tilanux_add_test(fractional_scale_protocol_test FractionalScaleProtocolTest.cpp tilanux-compositor-core PkgConfig::WaylandClient)
set_tests_properties(fractional_scale_protocol_test PROPERTIES TIMEOUT 30)

tilanux_add_test(fractional_scale_pixel_test FractionalScalePixelTest.cpp tilanux-compositor-core tilanux-render)
set_tests_properties(fractional_scale_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

tilanux_add_test(output_scale_test OutputScaleTest.cpp tilanux-input)
tilanux_add_test(display_types_test DisplayTypesTest.cpp tilanux-display)
tilanux_add_test(edid_test EdidTest.cpp tilanux-display)
tilanux_add_test(display_preferences_test DisplayPreferencesTest.cpp tilanux-display)
tilanux_add_test(recommended_scale_test RecommendedScaleTest.cpp tilanux-display)
tilanux_add_test(display_transform_test DisplayTransformTest.cpp tilanux-display)
tilanux_add_test(mirror_transform_test MirrorTransformTest.cpp tilanux-display)
tilanux_add_test(display_layout_test DisplayLayoutTest.cpp tilanux-display)
tilanux_add_test(chromeos_display_layout_test ChromeosDisplayLayoutTest.cpp tilanux-display)
tilanux_add_test(display_configuration_validator_test DisplayConfigurationValidatorTest.cpp tilanux-display)
tilanux_add_test(display_manager_test DisplayManagerTest.cpp tilanux-display)
tilanux_add_test(native_display_delegate_test NativeDisplayDelegateTest.cpp tilanux-display)
target_sources(native_display_delegate_test PRIVATE
    FakeNativeDisplayDelegate.cpp FakeNativeDisplayDelegate.h)
tilanux_add_test(display_configuration_controller_test DisplayConfigurationControllerTest.cpp tilanux-display)
target_sources(display_configuration_controller_test PRIVATE
    FakeNativeDisplayDelegate.cpp FakeNativeDisplayDelegate.h)
tilanux_add_test(night_light_test NightLightTest.cpp tilanux-display)
tilanux_add_test(display_config_service_test DisplayConfigServiceTest.cpp tilanux-display-ipc)
target_sources(display_config_service_test PRIVATE
    FakeNativeDisplayDelegate.cpp FakeNativeDisplayDelegate.h)

tilanux_add_test(presentation_test PresentationTest.cpp tilanux-compositor-core)
tilanux_add_test(presentation_protocol_test PresentationProtocolTest.cpp tilanux-compositor-core PkgConfig::WaylandClient)
add_executable(tilanux-presentation-client manual/PresentationClient.cpp)
target_link_libraries(tilanux-presentation-client PRIVATE tilanux-protocols PkgConfig::WaylandClient)

tilanux_add_test(drm_output_test DRMOutputTest.cpp tilanux-backend tilanux-compositor-core PkgConfig::WaylandClient)
target_sources(drm_output_test PRIVATE FakeDRMDevice.cpp)
set_tests_properties(drm_output_test PROPERTIES TIMEOUT 60 ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

tilanux_add_test(window_visual_test WindowVisualTest.cpp tilanux-decoration)
tilanux_add_test(window_visual_pixel_test WindowVisualPixelTest.cpp tilanux-decoration tilanux-render)
set_tests_properties(window_visual_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
add_executable(toolkit-resize-client visuals/ToolkitClient.cpp)
target_link_libraries(toolkit-resize-client PRIVATE Tilanux::UI)
# The GTK clients activate portal and gvfs services on the session bus.
tilanux_add_test(window_visual_toolkit_test WindowVisualToolkitTest.cpp tilanux-wayland-input tilanux-wayland-shell
    tilanux-decoration tilanux-render PkgConfig::WaylandClient)
target_compile_definitions(window_visual_toolkit_test PRIVATE
    TOOLKIT_RESIZE_CLIENT="$<TARGET_FILE:toolkit-resize-client>"
    ELECTRON_VISUAL_CLIENT="${CMAKE_CURRENT_SOURCE_DIR}/visuals/electron_client.js")
add_dependencies(window_visual_toolkit_test toolkit-resize-client)
set_tests_properties(window_visual_toolkit_test PROPERTIES TIMEOUT 70
    ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")

if(TILANUX_ENABLE_XWAYLAND)
    tilanux_add_test(xwayland_test XWaylandTest.cpp tilanux-xwayland tilanux-wayland-shell tilanux-wayland-input tilanux-render tilanux-decoration PkgConfig::WaylandClient)
    add_executable(xwayland-startup-fault manual/XWaylandStartupFault.cpp)
    target_compile_definitions(xwayland_test PRIVATE XWAYLAND_FAULT_PATH="$<TARGET_FILE:xwayland-startup-fault>")
    add_executable(x11-test-client xwayland/X11Client.cpp)
    target_link_libraries(x11-test-client PRIVATE PkgConfig::Xcb)
    target_compile_definitions(xwayland_test PRIVATE X11_TEST_CLIENT="$<TARGET_FILE:x11-test-client>"
        GTK_DND_CLIENT="${CMAKE_CURRENT_SOURCE_DIR}/dnd/gtk_client.py")
    add_dependencies(xwayland_test xwayland-startup-fault x11-test-client)
    set_tests_properties(xwayland_test PROPERTIES TIMEOUT 90 ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
endif()

tilanux_add_test(display_runtime_test DisplayRuntimeTest.cpp tilanux-display-runtime tilanux-session)

tilanux_add_test(capture_pixel_test CapturePixelTest.cpp tilanux-render)
tilanux_add_test(render_internals_test RenderInternalsTest.cpp tilanux-render PkgConfig::Gbm PkgConfig::Libdrm)
set_tests_properties(render_internals_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
set_tests_properties(capture_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(desk_switch_pixel_test DeskSwitchPixelTest.cpp tilanux-scene tilanux-render)
set_tests_properties(desk_switch_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(overview_pixel_test OverviewPixelTest.cpp tilanux-scene tilanux-render)
set_tests_properties(overview_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(wallpaper_pixel_test WallpaperPixelTest.cpp tilanux-scene tilanux-render)
set_tests_properties(wallpaper_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
set_tests_properties(image_capture_test PROPERTIES TIMEOUT 15)


tilanux_add_test(damage_test DamageTest.cpp tilanux-compositor-core)
tilanux_add_test(damage_pixel_test DamagePixelTest.cpp tilanux-scene tilanux-render)
set_tests_properties(damage_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(damage_gbm_test DamageGbmTest.cpp tilanux-scene tilanux-render PkgConfig::Gbm)
tilanux_add_test(dmabuf_format_gbm_test DmaBufFormatGbmTest.cpp tilanux-render PkgConfig::Gbm)
tilanux_add_test(capture_dmabuf_gbm_test CaptureDmaBufGbmTest.cpp tilanux-render PkgConfig::Gbm PkgConfig::Libdrm)

tilanux_add_test(idle_notify_protocol_test IdleNotifyProtocolTest.cpp tilanux-wayland-input PkgConfig::WaylandClient)

tilanux_add_test(auth_controller_test AuthControllerTest.cpp tilanux-auth)
tilanux_add_test(switcher_view_test SwitcherViewTest.cpp tilanux-switcher)
tilanux_add_test(shell_test ShellTest.cpp tilanux-shell-hosting tilanux-computer-control tilanux-session
    tilanux-wayland-input)
target_sources(shell_test PRIVATE ${PROJECT_SOURCE_DIR}/src/ComputerControlEnvironment.cpp)
tilanux_add_test(shell_gpu_pixel_test ShellGPUPixelTest.cpp tilanux-shell-composition tilanux-render
    tilanux-wayland-globals tilanux-headless tilanux-keyboard-settings)
target_compile_definitions(shell_gpu_pixel_test PRIVATE TILANUX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_tests_properties(shell_gpu_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
add_executable(tilanux-shell-memory-bench manual/ShellMemoryBench.cpp)
target_include_directories(tilanux-shell-memory-bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tilanux-shell-memory-bench PRIVATE tilanux-shell-on-screen-display tilanux-shell-dock-view
    tilanux-shell-wallpaper tilanux-shell-launchpad-view tilanux-shell-notifications-view tilanux-shell-notifications
    tilanux-shell-screen-capture
    tilanux-decoration tilanux-render tilanux-test-loop)
tilanux_add_test(panel_gpu_pixel_test PanelGPUPixelTest.cpp tilanux-shell-secure-presentation tilanux-render)
target_include_directories(panel_gpu_pixel_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
set_tests_properties(panel_gpu_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(switcher_gpu_pixel_test SwitcherGPUPixelTest.cpp tilanux-switcher tilanux-render)
set_tests_properties(switcher_gpu_pixel_test PROPERTIES ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;EGL_PLATFORM=surfaceless")
tilanux_add_test(auth_ui_test AuthUITest.cpp tilanux-shell-secure-presentation)
target_compile_definitions(auth_ui_test PRIVATE TILANUX_PO_DIR="${PROJECT_SOURCE_DIR}/po")
tilanux_add_test(greetd_backend_test GreetdBackendTest.cpp tilanux-auth)
# The Setup shell's session handoff: a stand-in assistant the shell starts,
# and a fake greeter in its own process holding the display manager's side.
add_executable(setup-assistant-stand-in setup/AssistantStandIn.cpp)
target_link_libraries(setup-assistant-stand-in PRIVATE Tilanux::Foundation)
add_executable(setup-fake-greeter setup/FakeGreeter.cpp)
target_link_libraries(setup-fake-greeter PRIVATE Tilanux::Foundation)
tilanux_add_test(setup_handoff_test SetupHandoffTest.cpp tilanux-shell-setup)
target_compile_definitions(setup_handoff_test PRIVATE
    TILANUX_TEST_ASSISTANT_STAND_IN="$<TARGET_FILE:setup-assistant-stand-in>"
    TILANUX_TEST_FAKE_GREETER="$<TARGET_FILE:setup-fake-greeter>")
add_dependencies(setup_handoff_test setup-assistant-stand-in setup-fake-greeter)
set_tests_properties(setup_handoff_test PROPERTIES TIMEOUT 90)
# The Installation role's utility stack: stand-in installer and utility
# processes, real Wayland and D-Bus clients of the shell.
add_executable(installation-client-stand-in installation/InstallationClientStandIn.cpp)
target_link_libraries(installation-client-stand-in PRIVATE Tilanux::Foundation tilanux-protocols
    PkgConfig::WaylandClient)
tilanux_add_test(installation_utilities_test InstallationUtilitiesTest.cpp tilanux-shell-installation
    tilanux-wayland-globals)
target_compile_definitions(installation_utilities_test PRIVATE
    TILANUX_TEST_INSTALLATION_CLIENT_STAND_IN="$<TARGET_FILE:installation-client-stand-in>")
add_dependencies(installation_utilities_test installation-client-stand-in)
set_tests_properties(installation_utilities_test PROPERTIES TIMEOUT 120)
tilanux_add_test(screen_saver_service_test ScreenSaverServiceTest.cpp tilanux-session)
tilanux_add_test(applications_service_test ApplicationsServiceTest.cpp tilanux-session)

tilanux_add_test(window_debug_service_test WindowDebugServiceTest.cpp tilanux-session)

tilanux_add_test(sleep_lock_test SleepLockTest.cpp tilanux-session)

tilanux_add_test(power_button_test PowerButtonTest.cpp tilanux-session)

tilanux_add_test(input_method_protocol_test InputMethodProtocolTest.cpp tilanux-wayland-input PkgConfig::WaylandClient)
set_tests_properties(input_method_protocol_test PROPERTIES TIMEOUT 45)

add_executable(input_method_settings_test InputMethodSettingsTest.cpp)
target_include_directories(input_method_settings_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(input_method_settings_test PRIVATE tilanux-input-method-settings
    GTest::gtest_main)
add_test(NAME input_method_settings_test COMMAND input_method_settings_test)

add_executable(input_method_launched_client input_method/LaunchedClient.cpp)
target_link_libraries(input_method_launched_client PRIVATE PkgConfig::WaylandClient)
tilanux_add_test(input_method_launcher_test InputMethodLauncherTest.cpp tilanux-wayland-input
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
tilanux_add_test(motion_playback_test MotionPlaybackTest.cpp tilanux-shell-wallpaper)
tilanux_add_test(motion_wallpaper_test MotionWallpaperTest.cpp tilanux-shell-wallpaper)
tilanux_add_test(motion_protocol_test MotionProtocolTest.cpp tilanux-motion-protocol)
target_compile_definitions(motion_protocol_test PRIVATE
    TILANUX_TEST_MOTION_DECODER="$<TARGET_FILE:tilanux-motion-decoder>"
    TILANUX_TEST_MOTION_ASSETS="${PROJECT_SOURCE_DIR}/../../Resources/Wallpapers/sources/motion")
add_dependencies(motion_protocol_test tilanux-motion-decoder)
# The helper's allocation answer, caps and plane extraction against GStreamer
# itself, and the hardware path end to end where a GPU is given.
tilanux_add_test(motion_pipeline_test MotionPipelineTest.cpp tilanux-motion-pipeline)
tilanux_add_test(motion_hardware_test MotionHardwareTest.cpp tilanux-shell-wallpaper tilanux-render PkgConfig::Gbm)
target_compile_definitions(motion_hardware_test PRIVATE
    TILANUX_TEST_MOTION_DECODER="$<TARGET_FILE:tilanux-motion-decoder>"
    TILANUX_TEST_MOTION_ASSETS="${PROJECT_SOURCE_DIR}/../../Resources/Wallpapers/sources/motion")
add_dependencies(motion_hardware_test tilanux-motion-decoder)
