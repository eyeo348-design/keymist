cmake_minimum_required(VERSION 3.21)

project(Keymist
    VERSION 0.1.0
    DESCRIPTION "Keymist, an independent cross-platform video editor"
    LANGUAGES CXX
)

# Compiler checks and shared target options.
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerSettings)

# ---------------------------------------------------------------------------
# Language and build settings
# ---------------------------------------------------------------------------

# C++20 is mandatory. CMAKE_CXX_STANDARD_REQUIRED prevents a silent fallback
# to an older standard; CMAKE_CXX_EXTENSIONS OFF disables compiler-specific
# language extensions (and selects /permissive- on MSVC).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Single-config generators (Makefiles, Ninja) default to Debug. Multi-config
# generators (Visual Studio) use CMAKE_CONFIGURATION_TYPES instead.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug Release RelWithDebInfo MinSizeRel)
endif()

# Provide compile_commands.json for clangd and other tooling.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Keep all binaries and libraries in known locations so the application can be
# run from the build tree without searching.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# The application is the only Qt consumer. Disabling it allows the C++20
# verification target to be configured and built on machines without Qt.
option(KEYMIST_BUILD_APP
    "Build the Keymist desktop application (requires Qt 6 Widgets)" ON)

enable_testing()

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------

add_subdirectory(src)
add_subdirectory(tests)
