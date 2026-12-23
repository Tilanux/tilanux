cmake_minimum_required(VERSION 3.22)
project(battery_warning_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(TilanuxUI REQUIRED)
find_package(GTest REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(Systemd REQUIRED IMPORTED_TARGET libsystemd)
find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
set(SERVICE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../tilanux-services)
add_executable(battery_warning_test BatteryWarningTest.cpp
    ${SERVICE_DIR}/battery/Battery.cpp
    ${SERVICE_DIR}/battery/BatteryWarning.cpp
    ${SERVICE_DIR}/Notification.cpp)
target_include_directories(battery_warning_test PRIVATE ${SERVICE_DIR} ${SERVICE_DIR}/battery
    ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(battery_warning_test PRIVATE Tilanux::Foundation GTest::gtest_main PkgConfig::Systemd)
enable_testing()
add_test(NAME battery_warning_test COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:battery_warning_test>)

add_executable(power_supply_test PowerSupplyTest.cpp
    ${SERVICE_DIR}/battery/Battery.cpp
    ${SERVICE_DIR}/battery/PowerSupply.cpp
    ${SERVICE_DIR}/Log.cpp)
target_include_directories(power_supply_test PRIVATE ${SERVICE_DIR} ${SERVICE_DIR}/battery
    ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(power_supply_test PRIVATE Tilanux::Foundation GTest::gtest_main)
add_test(NAME power_supply_test COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:power_supply_test>)
