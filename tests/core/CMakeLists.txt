# Unit tests for keymist_core. Core is Qt-independent, so this executable does
# not link Qt. GoogleTest discovers each TEST and TEST_F as its own CTest entry.

add_executable(keymist_core_tests
    logging/logging_test.cpp
    errors/error_test.cpp
    time/framerate_test.cpp
    time/samplerate_test.cpp
    time/time_conversion_test.cpp
    time/time_system_test.cpp
    time/timebase_test.cpp
    types/byte_size_test.cpp
    types/color_test.cpp
    types/geometry_test.cpp
    types/ids_test.cpp
    types/rational_test.cpp
    types/time_range_test.cpp
    types/time_value_test.cpp
    types/version_test.cpp
    uuid/uuid_generator_test.cpp
    uuid/uuid_test.cpp
    video/aspect_ratio_test.cpp
    video/custom_preset_test.cpp
    video/framerate_presets_test.cpp
    video/resolution_presets_test.cpp
    video/scan_mode_test.cpp
    video/sequence_config_test.cpp
    video/video_capabilities_test.cpp
    video/video_format_test.cpp
    video/video_profile_test.cpp
    video/video_resolution_test.cpp
    video/video_system_test.cpp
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
