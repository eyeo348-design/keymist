# Automated tests.
#
# GoogleTest is a test-only dependency. It is configured here, not in the
# production dependency module, so a normal build never downloads or links it.
#
# tests/cpp20 is a standalone C++20 toolchain probe. tests/core and tests/app
# contain GoogleTest suites for the modules that have implemented behavior.
# Future module tests belong in tests/<module>/ and are added here when that
# module has behavior worth testing.

include(TestDependencies)
include(GoogleTest)

# Threads::Threads is discovered centrally in cmake/Dependencies.cmake.

# Shared, header-only helpers such as TemporaryDirectory. It is an interface
# target so each test executable opts in without duplicating include paths.
add_library(keymist_test_support INTERFACE)
target_include_directories(keymist_test_support INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/support"
)

add_subdirectory(cpp20)
add_subdirectory(core)
add_subdirectory(commands)
add_subdirectory(media)
add_subdirectory(project)
add_subdirectory(project_io)
add_subdirectory(application)
add_subdirectory(app)
