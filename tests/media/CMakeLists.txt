# Keymist media model and probing tests.
#
# The media model tests use in-memory metadata only. The probing tests use a
# small fake ffprobe executable that is built from fake_ffprobe.cpp, so they
# exercise process execution, JSON parsing, normalization, caching, and
# cancellation deterministically without a real media file or ffprobe install.

add_executable(keymist_media_tests
    TestExecutable.cpp
    media_types_test.cpp
    media_source_test.cpp
    media_catalog_test.cpp
    media_validation_test.cpp
    probe_json_test.cpp
    probe_normalizer_test.cpp
    probe_cache_test.cpp
    probe_error_test.cpp
    probe_service_test.cpp
    probe_process_test.cpp
    probe_media_integration_test.cpp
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

# A deterministic stand-in for the external ffprobe tool. It is built into the
# same runtime directory as the tests, which locate it through the running
# executable rather than the working directory.
add_executable(keymist_fake_ffprobe
    fake_ffprobe.cpp
)

target_link_libraries(keymist_fake_ffprobe PRIVATE
    keymist_compile_options
)

add_dependencies(keymist_media_tests keymist_fake_ffprobe)

gtest_discover_tests(keymist_media_tests
    DISCOVERY_TIMEOUT 30
)
