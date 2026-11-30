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
# Language and build layout
# ---------------------------------------------------------------------------

# C++20 is mandatory. CMAKE_CXX_STANDARD_REQUIRED prevents a silent fallback
# to an older standard; CMAKE_CXX_EXTENSIONS OFF disables compiler-specific
# language extensions (and selects /permissive- on MSVC).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The Qt 6 MSVC binaries use the dynamic CRT (/MDd in Debug, /MD in Release),
# and future FFmpeg binaries will use the same. Select it explicitly so every
# Keymist target stays ABI-compatible and cannot silently switch to /MT.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

# Single-config generators (Makefiles, Ninja) default to Debug. Multi-config
# generators (Visual Studio) use CMAKE_CONFIGURATION_TYPES instead.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug Release RelWithDebInfo MinSizeRel)
endif()

# Provide compile_commands.json for clangd and other tooling. Multi-config
# generators do not support this file; use Ninja if you need it.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Keep all binaries and libraries in known locations so the application can be
# run from the build tree without searching.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# ---------------------------------------------------------------------------
# Toolchain and dependencies
# ---------------------------------------------------------------------------

include(CompilerSettings)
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
