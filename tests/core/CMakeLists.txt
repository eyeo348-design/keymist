# Unit tests for keymist_core. Core is Qt-independent, so this executable does
# not link Qt. GoogleTest discovers each TEST and TEST_F as its own CTest entry.

add_executable(keymist_core_tests
    logging/logging_test.cpp
    errors/error_test.cpp
)

target_link_libraries(keymist_core_tests PRIVATE
    keymist_core
    keymist_compile_options
    keymist_test_support
    GTest::gtest_main
)

gtest_discover_tests(keymist_core_tests
    DISCOVERY_TIMEOUT 30
)
