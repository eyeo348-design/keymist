# Platform and build-layout configuration for Keymist.
#
# This module keeps host-specific settings and artifact locations out of the
# root CMakeLists.txt. It is included before any targets are created.

# ---------------------------------------------------------------------------
# MSVC runtime library
# ---------------------------------------------------------------------------

# The Qt 6 MSVC binaries use the dynamic CRT (/MDd in Debug, /MD in Release),
# and future FFmpeg binaries will use the same. Select it explicitly so every
# Keymist target stays ABI-compatible and cannot silently switch to /MT.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

# ---------------------------------------------------------------------------
# Build type and tooling
# ---------------------------------------------------------------------------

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

# ---------------------------------------------------------------------------
# Artifact layout
# ---------------------------------------------------------------------------

# Keep all binaries and libraries in known locations so the application can be
# run from the build tree without searching.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
