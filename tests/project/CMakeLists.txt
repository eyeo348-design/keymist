# Keymist project domain model tests.
#
# The project module is Qt-independent, so these tests link neither Qt nor the
# UI. They use generated UUIDs and in-memory objects only; no real media file,
# clock, network, or GPU is involved.

add_executable(keymist_project_tests
    edit_operations_test.cpp
    project_types_test.cpp
    project_metadata_test.cpp
    media_model_test.cpp
    sequence_track_test.cpp
    timeline_model_test.cpp
    project_document_test.cpp
    project_validation_test.cpp
)

target_link_libraries(keymist_project_tests PRIVATE
    keymist_project
    keymist_core
    keymist_compile_options
    keymist_test_support
    GTest::gtest_main
)

gtest_discover_tests(keymist_project_tests
    DISCOVERY_TIMEOUT 30
)
