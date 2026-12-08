# Keymist media model tests.
#
# The media module is Qt-independent and performs no file access, decoding,
# probing, or playback. These tests use in-memory metadata and generated UUIDs
# only, so they need no media files, clock, network, or GPU.

add_executable(keymist_media_tests
    media_types_test.cpp
    media_source_test.cpp
    media_catalog_test.cpp
    media_validation_test.cpp
)

target_link_libraries(keymist_media_tests PRIVATE
    keymist_media
    keymist_core
    keymist_compile_options
    keymist_test_support
    GTest::gtest_main
)

target_include_directories(keymist_media_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

gtest_discover_tests(keymist_media_tests
    DISCOVERY_TIMEOUT 30
)
