# Unit tests for the Qt-independent command system. These tests link no Qt and
# do not create a window or event loop.

add_executable(keymist_commands_tests
    command_id_test.cpp
    command_registry_test.cpp
    command_shortcut_test.cpp
)

target_link_libraries(keymist_commands_tests PRIVATE
    keymist_commands
    keymist_core
    keymist_compile_options
    keymist_test_support
    GTest::gtest_main
)

gtest_discover_tests(keymist_commands_tests
    DISCOVERY_TIMEOUT 30
)
