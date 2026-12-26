# Third-party dependency discovery and version pins for Keymist.
#
# This is the central dependency entry point. It is included once from the root
# CMakeLists.txt before any targets are created, so the version pins below are
# available to every later module, including the test-only module.
#
# Strategy (see docs/development/DEPENDENCY_MANAGEMENT.md):
#   - Dependencies already maintained by the development environment (Qt 6,
#     Threads) are discovered with find_package and consumed through imported
#     targets.
#   - Small, source-only dependencies may be fetched with FetchContent when they
#     are pinned to an immutable tag; that is handled in
#     cmake/TestDependencies.cmake.
#   - A normal application build never downloads anything.

# ---------------------------------------------------------------------------
# Pinned dependency versions
# ---------------------------------------------------------------------------
#
# Update a version in exactly one place. Keep these values in sync with
# docs/development/DEPENDENCY_MANAGEMENT.md and, for Qt, the CI workflow.

# Qt 6 Widgets. 6.5 is the minimum supported version; the 6.8 LTS line is
# recommended. Qt is an externally installed dependency and is never downloaded
# or rebuilt by this build system.
set(KEYMIST_QT_MIN_VERSION "6.5")

# GoogleTest (tests only). The tag is an immutable release tag, never a branch.
# The minimum guards a locally installed copy; the tag pins the fetched copy.
set(KEYMIST_GOOGLETEST_MIN_VERSION "1.14")
set(KEYMIST_GOOGLETEST_TAG "v1.14.0")

# FFmpeg minimum supported release. FFmpeg is optional and disabled by default;
# when enabled Keymist links only libavformat, libavcodec, and libavutil for
# metadata probing. See docs/media/FFMPEG_INTEGRATION.md for the technical
# integration contract and docs/licensing/FFMPEG_POLICY.md for the licensing
# policy (which is separate from the technical integration).
set(KEYMIST_FFMPEG_MIN_VERSION "6.0")

# ---------------------------------------------------------------------------
# Threads (core and tests)
# ---------------------------------------------------------------------------
#
# std::thread and std::jthread need the platform thread library. On Windows
# Threads::Threads is empty; on Linux it carries -pthread. It is discovered once
# here so core and the tests share a single declaration.

find_package(Threads REQUIRED)

# ---------------------------------------------------------------------------
# Qt 6 (application only)
# ---------------------------------------------------------------------------
#
# Qt is only needed by the application. Configure with
# -DKEYMIST_BUILD_APP=OFF to build tests and toolchain checks on machines
# without Qt.

if(KEYMIST_BUILD_APP)
    find_package(Qt6 ${KEYMIST_QT_MIN_VERSION} QUIET
        COMPONENTS Core Gui Widgets)

    if(NOT Qt6_FOUND)
        set(KEYMIST_MISSING_QT_COMPONENTS "")
        foreach(component Core Gui Widgets)
            if(NOT Qt6${component}_FOUND)
                list(APPEND KEYMIST_MISSING_QT_COMPONENTS ${component})
            endif()
        endforeach()
        string(REPLACE ";" ", " KEYMIST_MISSING_QT_COMPONENTS
            "${KEYMIST_MISSING_QT_COMPONENTS}")

        message(FATAL_ERROR
            "Qt ${KEYMIST_QT_MIN_VERSION} or newer is required to build the "
            "Keymist application, but it was not found.\n"
            "Missing components: ${KEYMIST_MISSING_QT_COMPONENTS}.\n"
            "Point CMAKE_PREFIX_PATH at the Qt kit (for example "
            "-DCMAKE_PREFIX_PATH=/opt/Qt/6.8.3/gcc_64 or set the "
            "CMAKE_PREFIX_PATH environment variable), or configure with "
            "-DKEYMIST_BUILD_APP=OFF to build only the tests and toolchain "
            "checks.")
    endif()

    message(STATUS "Found Qt ${Qt6_VERSION} (Core, Gui, Widgets)")
endif()

# ---------------------------------------------------------------------------
# FFmpeg (optional, technical integration)
# ---------------------------------------------------------------------------
#
# FFmpeg is NOT linked by default. Enabling it is an explicit build decision
# (KEYMIST_ENABLE_FFMPEG=ON); official redistribution remains independently
# blocked until the Keymist license is finalized and the distribution profile
# (docs/licensing/FFMPEG_POLICY.md) is satisfied.
#
# The FFmpeg-enabled build is independent of the desktop application: it works
# with KEYMIST_BUILD_APP=OFF so the native media backend and tests can be built
# on machines without Qt.
#
# Discovery uses the project-local FindFFmpeg.cmake module, which validates
# headers and libraries, refuses mismatched header/ABI combinations where they
# can be detected, and provides FFmpeg::avformat, FFmpeg::avcodec, and
# FFmpeg::avutil imported targets. Only those three libraries are required for
# metadata probing; swscale and swresample are not linked.

set(KEYMIST_HAS_FFMPEG OFF)

if(KEYMIST_ENABLE_FFMPEG)
    # Resolve FFmpeg root from the explicit cache variable. CMAKE_PREFIX_PATH
    # and pkg-config are also considered by FindFFmpeg.cmake.
    if(KEYMIST_FFMPEG_ROOT)
        if(NOT IS_DIRECTORY "${KEYMIST_FFMPEG_ROOT}")
            message(FATAL_ERROR
                "KEYMIST_FFMPEG_ROOT is set to '${KEYMIST_FFMPEG_ROOT}', "
                "but that directory does not exist. Point it at the FFmpeg "
                "installation prefix (containing include/, lib/, and bin/), "
                "or clear it and configure with -DKEYMIST_ENABLE_FFMPEG=OFF.")
        endif()
    endif()

    find_package(FFmpeg ${KEYMIST_FFMPEG_MIN_VERSION} QUIET
        COMPONENTS avformat avcodec avutil)

    if(NOT FFmpeg_FOUND OR NOT TARGET FFmpeg::avformat OR
       NOT TARGET FFmpeg::avcodec OR NOT TARGET FFmpeg::avutil)
        set(KEYMIST_MISSING_FFMPEG_COMPONENTS "")
        foreach(component avformat avcodec avutil)
            if(NOT FFmpeg_${component}_FOUND)
                list(APPEND KEYMIST_MISSING_FFMPEG_COMPONENTS ${component})
            endif()
        endforeach()
        string(REPLACE ";" ", " KEYMIST_MISSING_FFMPEG_COMPONENTS
            "${KEYMIST_MISSING_FFMPEG_COMPONENTS}")

        set(_ffmpeg_reason)
        if(FFmpeg_ERROR_REASON)
            set(_ffmpeg_reason "\nReason: ${FFmpeg_ERROR_REASON}")
        endif()

        if(NOT KEYMIST_MISSING_FFMPEG_COMPONENTS)
            set(KEYMIST_MISSING_FFMPEG_COMPONENTS
                "avformat, avcodec, avutil (or version requirement)")
        endif()

        message(FATAL_ERROR
            "FFmpeg ${KEYMIST_FFMPEG_MIN_VERSION} or newer is required because "
            "KEYMIST_ENABLE_FFMPEG is ON, but a usable FFmpeg installation was "
            "not found.${_ffmpeg_reason}\n"
            "Missing components: ${KEYMIST_MISSING_FFMPEG_COMPONENTS}.\n"
            "Install an FFmpeg development package (headers, shared libraries/"
            "import libraries, and runtime DLLs on Windows) or point "
            "KEYMIST_FFMPEG_ROOT / CMAKE_PREFIX_PATH at one, or configure with "
            "-DKEYMIST_ENABLE_FFMPEG=OFF to build without FFmpeg.")
    endif()

    message(STATUS "Found FFmpeg ${FFmpeg_VERSION} "
        "(avformat ${FFmpeg_avformat_ABI_VERSION}, "
        "avcodec ${FFmpeg_avcodec_ABI_VERSION}, "
        "avutil ${FFmpeg_avutil_ABI_VERSION})")

    message(STATUS
        "FFmpeg technical integration is enabled. Official redistribution is "
        "still blocked pending the Keymist license decision and Profile A "
        "compliance verification (docs/licensing/FFMPEG_POLICY.md).")

    set(FFmpeg_REQUIRED_COMPONENTS avformat avcodec avutil)
    set(KEYMIST_HAS_FFMPEG ON)
endif()
