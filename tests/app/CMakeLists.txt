# Unit tests for the Qt-independent application lifecycle library. The tests do
# not link Qt and do not create a window, so they run headlessly.

add_executable(keymist_app_tests
    commands/application_commands_test.cpp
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

# The configuration service and its tests use QSettings/QByteArray directly,
# so these tests link Qt Core but do not create a QApplication or a window.
# They are skipped when the application (and therefore Qt) is disabled.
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
        Qt6::Core
    )

    gtest_discover_tests(keymist_configuration_tests
        DISCOVERY_TIMEOUT 30
    )
endif()

# The Qt action adapter tests construct a QApplication and widgets. They are
# built only when Qt and the UI target are available. The offscreen platform
# keeps them headless on CI machines without a display server.
if(TARGET keymist_ui)
    add_executable(keymist_ui_tests
        commands/command_action_test.cpp
    )

    target_link_libraries(keymist_ui_tests PRIVATE
        keymist_ui
        keymist_commands
        keymist_core
        keymist_compile_options
        keymist_test_support
        GTest::gtest
        Qt6::Widgets
    )

    gtest_discover_tests(keymist_ui_tests
        DISCOVERY_TIMEOUT 30
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()
