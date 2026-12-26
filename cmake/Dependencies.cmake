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
# FFmpeg (application only, optional)
# ---------------------------------------------------------------------------
#
# FFmpeg is NOT integrated by default. Enabling it requires a licensing decision
# and is gated behind KEYMIST_ENABLE_FFMPEG. See docs/licensing/FFMPEG_POLICY.md
# for the approved build profiles and configure flags.
#
# When enabled, FFmpeg is discovered with find_package() and consumed through
# imported targets (FFmpeg::avformat, FFmpeg::avcodec, ...). FFmpeg must not be
# required until a target actually uses it, and its build and licensing model
# must comply with the approved profile (profile-a: --disable-gpl,
# --disable-nonfree, --enable-shared, --disable-static).

if(KEYMIST_BUILD_APP AND KEYMIST_ENABLE_FFMPEG)
    set(KEYMIST_FFMPEG_MIN_VERSION "6.0")

    # Resolve FFmpeg root from cache variable or CMAKE_PREFIX_PATH.
    if(KEYMIST_FFMPEG_ROOT)
        list(PREPEND CMAKE_PREFIX_PATH "${KEYMIST_FFMPEG_ROOT}")
    endif()

    find_package(FFmpeg ${KEYMIST_FFMPEG_MIN_VERSION} QUIET
        COMPONENTS avcodec avformat avutil swscale swresample)

    if(NOT FFmpeg_FOUND)
        set(KEYMIST_MISSING_FFMPEG_COMPONENTS "")
        foreach(component avcodec avformat avutil swscale swresample)
            if(NOT FFmpeg${component}_FOUND)
                list(APPEND KEYMIST_MISSING_FFMPEG_COMPONENTS ${component})
            endif()
        endforeach()
        string(REPLACE ";" ", " KEYMIST_MISSING_FFMPEG_COMPONENTS
            "${KEYMIST_MISSING_FFMPEG_COMPONENTS}")

        message(FATAL_ERROR
            "FFmpeg ${KEYMIST_FFMPEG_MIN_VERSION} or newer is required because "
            "KEYMIST_ENABLE_FFMPEG is ON, but it was not found.\n"
            "Missing components: ${KEYMIST_MISSING_FFMPEG_COMPONENTS}.\n"
            "Install FFmpeg or point CMAKE_PREFIX_PATH / KEYMIST_FFMPEG_ROOT at "
            "an FFmpeg installation, or configure with "
            "-DKEYMIST_ENABLE_FFMPEG=OFF to build without FFmpeg.")
    endif()

    message(STATUS "Found FFmpeg ${FFmpeg_VERSION} "
        "(avcodec, avformat, avutil, swscale, swresample)")

    # Validate licensing compliance: official redistributable builds must not
    # enable --enable-gpl or --enable-nonfree. This is a best-effort check based
    # on the FFmpeg build configuration reported by pkg-config or the imported
    # target properties; a missing or inconclusive result is reported as a
    # warning, not a hard failure, because FFmpeg's CMake package does not always
    # expose configure flags.
    if(FFmpeg_VERSION)
        # NOTE: FFmpeg's CMake package does not reliably expose the configure
        # flags used to build it. The licensing compliance of an FFmpeg
        # installation must be verified manually (see docs/licensing/
        # FFMPEG_CONFIGURATION.md section 2.7). CMake cannot enforce this
        # automatically without inspecting the FFmpeg build configuration.
        message(STATUS
            "FFmpeg licensing compliance must be verified manually: confirm "
            "the installation was built with --disable-gpl --disable-nonfree "
            "--enable-shared --disable-static (profile-a). See "
            "docs/licensing/FFMPEG_CONFIGURATION.md.")
    endif()

    # Expose imported targets for consumers. keymist_media or a future media
    # decoding module may link these when FFmpeg integration is implemented.
    set(FFmpeg_REQUIRED_COMPONENTS avcodec avformat avutil swscale swresample)
endif()
