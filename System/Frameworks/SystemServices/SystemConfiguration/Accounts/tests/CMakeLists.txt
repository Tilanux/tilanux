find_package(GTest REQUIRED)
include(GoogleTest)
# Property tests (AccountValidationPropertyTest.cpp) use RapidCheck's Google
# Test integration (rapidcheck/gtest.h, RC_GTEST_PROP). librapidcheck-dev ships
# the find_package config and installs the gtest header on the default include
# path, so the rapidcheck target alone carries it.
find_package(rapidcheck REQUIRED)

# crypt(3) is private to the client; the hashing test verifies hashes directly.
find_library(ACCOUNTS_TEST_CRYPT_LIBRARY crypt REQUIRED)

add_executable(accounts-client-tests
    AccountPictureTest.cpp AccountValidationTest.cpp AccountValidationPropertyTest.cpp
    AccountsTest.cpp PasswordHashTest.cpp)
target_link_libraries(accounts-client-tests
    PRIVATE Tilanux::AccountsClient GTest::gtest_main rapidcheck ${ACCOUNTS_TEST_CRYPT_LIBRARY})
# Each case owns org.freedesktop.Accounts on the shared session bus.
gtest_discover_tests(accounts-client-tests PROPERTIES RESOURCE_LOCK accounts-session-bus)
