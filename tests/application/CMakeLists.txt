# Keymist application-service tests.
#
# The application services are Qt-independent, so these tests link no Qt, do
# not create a window or event loop, and exercise project lifecycle, media
# import, timeline coordination, command-to-service integration, and explicit
# dependency ownership with temporary files and an in-process fake probe
# backend. No real project or media file is used.

add_executable(keymist_application_tests
    application_settings_test.cpp
    edit_operations_test.cpp
    project_session_test.cpp
    media_import_service_test.cpp
    timeline_service_test.cpp
    command_integration_test.cpp
    application_services_test.cpp
    undo_history_test.cpp
)

target_link_libraries(keymist_application_tests PRIVATE
    keymist_application
    keymist_commands
    keymist_project_io
    keymist_project
    keymist_media
    keymist_core
    keymist_compile_options
    keymist_test_support
    GTest::gtest_main
)

gtest_discover_tests(keymist_application_tests
    DISCOVERY_TIMEOUT 30
)
