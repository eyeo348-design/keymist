# Test-only third-party dependencies.
#
# This module is included only from tests/CMakeLists.txt. A normal build with
# KEYMIST_BUILD_TESTS=OFF never looks for or downloads GoogleTest, so the
# production dependency graph stays free of test frameworks.
#
# GoogleTest is resolved in this order:
#   1. a locally installed GoogleTest 1.14 or newer (find_package);
#   2. a pinned FetchContent checkout of the v1.14.0 release tag, when
#      KEYMIST_FETCH_GOOGLETEST is ON (the default).
#
# Disable automatic fetching with -DKEYMIST_FETCH_GOOGLETEST=OFF to require a
# local installation. FetchContent is used only for this test-only dependency
# and always targets an immutable release tag, never a development branch.

option(KEYMIST_FETCH_GOOGLETEST
    "Download GoogleTest when it is not installed locally" ON)

find_package(GTest 1.14 QUIET)

if(GTest_FOUND)
    if(GTest_VERSION)
        message(STATUS "Found GoogleTest ${GTest_VERSION}")
    else()
        message(STATUS "Found GoogleTest")
    endif()
else()
    if(NOT KEYMIST_FETCH_GOOGLETEST)
        message(FATAL_ERROR
            "GoogleTest 1.14 or newer was not found, and automatic fetching is "
            "disabled (KEYMIST_FETCH_GOOGLETEST=OFF).\n"
            "Install GoogleTest for your platform (for example through vcpkg, "
            "a distribution package, or a source build) and point "
            "CMAKE_PREFIX_PATH at it, or configure with "
            "-DKEYMIST_FETCH_GOOGLETEST=ON.")
    endif()

    include(FetchContent)

    # Build the smallest usable GoogleTest: the core library and gtest_main.
    # The MSVC runtime must match Keymist's dynamic runtime (/MD and /MDd).
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
        GIT_SHALLOW TRUE
        GIT_PROGRESS TRUE
    )

    FetchContent_MakeAvailable(googletest)
    message(STATUS "GoogleTest 1.14.0 fetched from source")
endif()
