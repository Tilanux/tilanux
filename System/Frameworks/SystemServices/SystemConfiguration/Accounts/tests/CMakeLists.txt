find_package(GTest REQUIRED)
include(GoogleTest)

# crypt(3) is private to the client; the hashing test verifies hashes directly.
find_library(ACCOUNTS_TEST_CRYPT_LIBRARY crypt REQUIRED)

add_executable(accounts-client-tests
    AccountPictureTest.cpp AccountValidationTest.cpp AccountsTest.cpp PasswordHashTest.cpp)
target_link_libraries(accounts-client-tests
    PRIVATE Tilanux::AccountsClient GTest::gtest_main ${ACCOUNTS_TEST_CRYPT_LIBRARY})
# Each case owns org.freedesktop.Accounts on the shared session bus.
gtest_discover_tests(accounts-client-tests PROPERTIES RESOURCE_LOCK accounts-session-bus)
