cmake_minimum_required(VERSION 3.21)

project(Keymist
    VERSION 0.1.0
    DESCRIPTION "Keymist, an independent cross-platform video editor"
    LANGUAGES CXX
)

# Reusable build configuration lives in cmake/ so the root stays declarative.
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# ---------------------------------------------------------------------------
# Build options
# ---------------------------------------------------------------------------

# include(CTest) defines BUILD_TESTING and enables testing when it is ON. The
# Keymist option defaults to the same value, so -DBUILD_TESTING=OFF disables the
# suite unless KEYMIST_BUILD_TESTS is set explicitly.
include(CTest)

option(KEYMIST_BUILD_APP
    "Build the Keymist desktop application (requires Qt 6 Widgets)" ON)
option(KEYMIST_BUILD_TESTS
    "Build the Keymist test suite" ${BUILD_TESTING})
option(KEYMIST_ENABLE_WARNINGS
    "Enable compiler warnings (warnings are never treated as errors)" ON)
option(KEYMIST_ENABLE_INSTALL
    "Generate install rules for the application" ON)
option(KEYMIST_ENABLE_ASAN
    "Enable AddressSanitizer for GCC/Clang development builds" OFF)
option(KEYMIST_ENABLE_UBSAN
    "Enable UndefinedBehaviorSanitizer for GCC/Clang development builds" OFF)
option(KEYMIST_ENABLE_DEBUG_DIAGNOSTICS
    "Enable extra Debug-only diagnostics and frame pointers" OFF)

# FFmpeg integration options. FFmpeg is not linked by default; enabling it is a
# deliberate licensing and distribution decision. See docs/licensing/FFMPEG_POLICY.md.
option(KEYMIST_ENABLE_FFMPEG
    "Enable FFmpeg media backend integration (requires licensing review)" OFF)
set(KEYMIST_FFMPEG_PROFILE "profile-a" CACHE STRING
    "FFmpeg build profile: profile-a (official redistributable)")
set(KEYMIST_FFMPEG_ROOT ""
    CACHE PATH "Path to FFmpeg installation root (headers, libraries, binaries)")

# ---------------------------------------------------------------------------
# Language standard
# ---------------------------------------------------------------------------

# C++20 is mandatory. CMAKE_CXX_STANDARD_REQUIRED prevents a silent fallback
# to an older standard; CMAKE_CXX_EXTENSIONS OFF disables compiler-specific
# language extensions (and selects /permissive- on MSVC).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
# Platform, toolchain, and dependencies
# ---------------------------------------------------------------------------

include(PlatformConfig)
include(CompilerOptions)
include(Dependencies)

if(KEYMIST_ENABLE_INSTALL)
    include(GNUInstallDirs)
endif()

if(KEYMIST_BUILD_TESTS AND NOT BUILD_TESTING)
    # include(CTest) enables testing only when BUILD_TESTING is ON. Honour an
    # explicit KEYMIST_BUILD_TESTS=ON without enabling the feature twice.
    enable_testing()
endif()

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------

add_subdirectory(src)

if(KEYMIST_BUILD_TESTS)
    add_subdirectory(tests)
endif()

# ---------------------------------------------------------------------------
# Architecture boundary checks
# ---------------------------------------------------------------------------

include(ArchitectureChecks)
