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

option(KEYMIST_BUILD_APP
    "Build the Keymist desktop application (requires Qt 6 Widgets)" ON)
option(KEYMIST_BUILD_TESTS
    "Build the test suite and enable CTest" ON)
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

if(KEYMIST_BUILD_TESTS)
    enable_testing()
endif()

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------

add_subdirectory(src)

if(KEYMIST_BUILD_TESTS)
    add_subdirectory(tests)
endif()
