# Compiler validation and shared compile options for Keymist.
#
# The C++20 standard itself is set globally in the root CMakeLists.txt so that
# no target can accidentally fall back to an older standard. This module adds
# the compiler-specific checks and warning options that targets opt into by
# linking `keymist_compile_options`.

# ---------------------------------------------------------------------------
# Supported compilers
# ---------------------------------------------------------------------------

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    set(KEYMIST_MINIMUM_COMPILER_VERSION "19.30")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(KEYMIST_MINIMUM_COMPILER_VERSION "11.0")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    set(KEYMIST_MINIMUM_COMPILER_VERSION "14.0")
else()
    message(FATAL_ERROR
        "Unsupported C++ compiler '${CMAKE_CXX_COMPILER_ID}' "
        "(${CMAKE_CXX_COMPILER}).\n"
        "Keymist supports MSVC 19.30+ (Visual Studio 2022), GCC 11+, and "
        "Clang 14+. Select a supported compiler with CMAKE_CXX_COMPILER or "
        "configure with a supported toolchain.")
endif()

if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS KEYMIST_MINIMUM_COMPILER_VERSION)
    message(FATAL_ERROR
        "Unsupported ${CMAKE_CXX_COMPILER_ID} version "
        "${CMAKE_CXX_COMPILER_VERSION}.\n"
        "Keymist requires C++20, which needs "
        "${CMAKE_CXX_COMPILER_ID} ${KEYMIST_MINIMUM_COMPILER_VERSION} or "
        "newer. Upgrade the compiler or select a supported toolchain with "
        "CMAKE_CXX_COMPILER.")
endif()

message(STATUS
    "Keymist compiler: ${CMAKE_CXX_COMPILER_ID} "
    "${CMAKE_CXX_COMPILER_VERSION} (C++20)")

# ---------------------------------------------------------------------------
# Shared target options
# ---------------------------------------------------------------------------

add_library(keymist_compile_options INTERFACE)

# Requiring the feature at target level ensures every consumer uses C++20 even
# if the global standard setting is ever changed.
target_compile_features(keymist_compile_options INTERFACE cxx_std_20)

# Conformance flags are always applied; warning flags are optional so that
# third-party or generated code can be built without them if necessary.
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(keymist_compile_options INTERFACE
        /permissive-
        /Zc:__cplusplus
    )

    if(KEYMIST_ENABLE_WARNINGS)
        target_compile_options(keymist_compile_options INTERFACE /W4)
    endif()
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
    AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    # clang-cl understands MSVC-style diagnostics but not every MSVC flag.
    if(KEYMIST_ENABLE_WARNINGS)
        target_compile_options(keymist_compile_options INTERFACE /W4)
    endif()
elseif(KEYMIST_ENABLE_WARNINGS)
    target_compile_options(keymist_compile_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()
