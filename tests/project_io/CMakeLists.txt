# Keymist project I/O tests.
#
# These tests exercise the on-disk project format: in-memory round trips,
# deterministic output, version policy, corruption handling, resource limits,
# atomic save behavior, and media path resolution. No real media file is opened,
# probed, decoded, or downloaded.

add_executable(keymist_project_io_tests
    project_serialization_test.cpp
    project_file_test.cpp
)

target_link_libraries(keymist_project_io_tests PRIVATE
    keymist_project_io
    keymist_project
    keymist_media
    keymist_core
    keymist_compile_options
    keymist_test_support
    GTest::gtest_main
)

gtest_discover_tests(keymist_project_io_tests
    DISCOVERY_TIMEOUT 30
)
