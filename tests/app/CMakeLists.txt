# Unit tests for the Qt-independent application lifecycle library. The tests do
# not link Qt and do not create a window, so they run headlessly.

add_executable(keymist_app_tests
    lifecycle/lifecycle_test.cpp
)

target_link_libraries(keymist_app_tests PRIVATE
    keymist_lifecycle
    keymist_compile_options
    keymist_test_support
    GTest::gtest_main
)

gtest_discover_tests(keymist_app_tests
    DISCOVERY_TIMEOUT 30
)

# The configuration service uses QSettings, so these tests link Qt Core but do
# not create a QApplication or a window. They are skipped when the application
# (and therefore Qt) is disabled.
if(TARGET keymist_configuration)
    add_executable(keymist_configuration_tests
        configuration/configuration_test.cpp
        configuration/settings_draft_test.cpp
    )

    target_link_libraries(keymist_configuration_tests PRIVATE
        keymist_configuration
        keymist_lifecycle
        keymist_compile_options
        keymist_test_support
        GTest::gtest_main
    )

    gtest_discover_tests(keymist_configuration_tests
        DISCOVERY_TIMEOUT 30
    )
endif()
