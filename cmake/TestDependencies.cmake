# Test-only third-party dependencies.
#
# This module is included only from tests/CMakeLists.txt. A normal build with
# KEYMIST_BUILD_TESTS=OFF never looks for or downloads GoogleTest, so the
# production dependency graph stays free of test frameworks.
#
# It uses the version pins from cmake/Dependencies.cmake, which the root
# CMakeLists.txt includes earlier, so GoogleTest is declared in one place.
#
# GoogleTest is resolved in this order:
#   1. a locally installed GoogleTest (find_package);
#   2. a pinned FetchContent checkout of the release tag, when
#      KEYMIST_FETCH_GOOGLETEST is ON (the default).
#
# Disable automatic fetching with -DKEYMIST_FETCH_GOOGLETEST=OFF to require a
# local installation. FetchContent is used only for this test-only dependency
# and always targets an immutable release tag, never a development branch.

option(KEYMIST_FETCH_GOOGLETEST
    "Download GoogleTest when it is not installed locally" ON)

find_package(GTest ${KEYMIST_GOOGLETEST_MIN_VERSION} QUIET)

if(GTest_FOUND)
    if(GTest_VERSION)
        message(STATUS "Found GoogleTest ${GTest_VERSION}")
    else()
        message(STATUS "Found GoogleTest")
    endif()
else()
    if(NOT KEYMIST_FETCH_GOOGLETEST)
        message(FATAL_ERROR
            "GoogleTest ${KEYMIST_GOOGLETEST_MIN_VERSION} or newer was not "
            "found, and automatic fetching is disabled "
            "(KEYMIST_FETCH_GOOGLETEST=OFF).\n"
            "Install GoogleTest for your platform and point CMAKE_PREFIX_PATH "
            "at it, or configure with -DKEYMIST_FETCH_GOOGLETEST=ON.")
    endif()

    include(FetchContent)

    # Build the smallest usable GoogleTest: the core library and gtest_main.
    # The MSVC runtime must match Keymist's dynamic runtime (/MD and /MDd).
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

    # UPDATE_DISCONNECTED keeps later configures from running a Git update on an
    # already downloaded copy, which avoids needless network use. The first
    # configure still downloads the pinned tag. For a fully offline build where
    # the sources are already present, configure with
    # -DFETCHCONTENT_FULLY_DISCONNECTED=ON. After changing the tag, delete
    # build/<preset>/_deps so the new revision is downloaded.
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG ${KEYMIST_GOOGLETEST_TAG}
        GIT_SHALLOW TRUE
        GIT_PROGRESS TRUE
        UPDATE_DISCONNECTED TRUE
    )

    FetchContent_MakeAvailable(googletest)
    message(STATUS
        "GoogleTest ${KEYMIST_GOOGLETEST_TAG} provided by FetchContent")
endif()
