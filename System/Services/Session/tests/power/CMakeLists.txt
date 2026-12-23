cmake_minimum_required(VERSION 3.22)
project(power_policy_test LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(TilanuxUI REQUIRED)
find_package(TilanuxClients REQUIRED COMPONENTS display)
find_package(GTest REQUIRED)
find_package(PkgConfig REQUIRED)
find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
set(SERVICE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../tilanux-services)
add_subdirectory(${SERVICE_DIR}/idle ${CMAKE_CURRENT_BINARY_DIR}/idle)
add_subdirectory(${SERVICE_DIR}/../SessionEnvironment ${CMAKE_CURRENT_BINARY_DIR}/SessionEnvironment)
add_executable(power_policy_test PowerPolicyTest.cpp
    ${SERVICE_DIR}/Log.cpp
    ${SERVICE_DIR}/brightness/BrightnessManager.cpp
    ${SERVICE_DIR}/brightness/DdcWorker.cpp
    ${SERVICE_DIR}/power/DisplayPolicy.cpp)
target_include_directories(power_policy_test PRIVATE ${SERVICE_DIR} ${SERVICE_DIR}/power
    ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(power_policy_test PRIVATE Tilanux::DisplayClient tilanux-idle-backend tilanux-session-environment
    Tilanux::Foundation GTest::gtest_main)
enable_testing()
add_test(NAME power_policy_test COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:power_policy_test>)
