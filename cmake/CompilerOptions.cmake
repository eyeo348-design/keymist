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
# Build-type flags
# ---------------------------------------------------------------------------

# GCC and Clang with the GNU frontend share the -O/-g/-Wall flag family.
# clang-cl uses MSVC-style flags and is handled separately.
set(KEYMIST_GNU_STYLE_COMPILER OFF)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(KEYMIST_GNU_STYLE_COMPILER ON)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
    AND NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(KEYMIST_GNU_STYLE_COMPILER ON)
endif()

if(KEYMIST_GNU_STYLE_COMPILER)
    # CMake defaults Release to -O3 for GCC and Clang. Keymist standardizes on
    # -O2: predictable performance without the extra code-size and compile-time
    # cost. Any other flags the user supplied are preserved.
    string(REPLACE "-O3" "-O2" KEYMIST_RELEASE_FLAGS
        "${CMAKE_CXX_FLAGS_RELEASE}")
    set(CMAKE_CXX_FLAGS_RELEASE "${KEYMIST_RELEASE_FLAGS}" CACHE STRING
        "Flags used by the C++ compiler during Release builds" FORCE)
endif()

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

# ---------------------------------------------------------------------------
# Optional development diagnostics
# ---------------------------------------------------------------------------

if(KEYMIST_ENABLE_ASAN OR KEYMIST_ENABLE_UBSAN)
    if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        message(FATAL_ERROR
            "KEYMIST_ENABLE_ASAN and KEYMIST_ENABLE_UBSAN are supported only "
            "with GCC or Clang using the GNU frontend.\n"
            "Use a Linux GCC/Clang build, or configure with both sanitizer "
            "options disabled.")
    endif()

    if(CMAKE_CONFIGURATION_TYPES)
        message(FATAL_ERROR
            "Sanitizers require a single-config generator so that the build "
            "type is known at configure time.\n"
            "Use Ninja or Unix Makefiles in a separate build directory, for "
            "example: cmake -S . -B build/linux-asan -G Ninja "
            "-DCMAKE_BUILD_TYPE=Debug -DKEYMIST_ENABLE_ASAN=ON")
    endif()

    string(TOUPPER "${CMAKE_BUILD_TYPE}" KEYMIST_BUILD_TYPE_UPPER)
    if(KEYMIST_BUILD_TYPE_UPPER STREQUAL "RELEASE"
        OR KEYMIST_BUILD_TYPE_UPPER STREQUAL "MINSIZEREL")
        message(FATAL_ERROR
            "Sanitizers are development tools and are not applied to Release "
            "or MinSizeRel builds.\n"
            "Configure a Debug or RelWithDebInfo build instead, for example: "
            "-DCMAKE_BUILD_TYPE=Debug")
    endif()

    set(KEYMIST_SANITIZER_COMPILE_FLAGS "")
    set(KEYMIST_SANITIZER_LINK_FLAGS "")

    if(KEYMIST_ENABLE_ASAN)
        list(APPEND KEYMIST_SANITIZER_COMPILE_FLAGS -fsanitize=address)
        list(APPEND KEYMIST_SANITIZER_LINK_FLAGS -fsanitize=address)
    endif()

    if(KEYMIST_ENABLE_UBSAN)
        list(APPEND KEYMIST_SANITIZER_COMPILE_FLAGS -fsanitize=undefined)
        list(APPEND KEYMIST_SANITIZER_LINK_FLAGS -fsanitize=undefined)
    endif()

    # Frame pointers keep sanitizer and profiler stack traces useful.
    list(APPEND KEYMIST_SANITIZER_COMPILE_FLAGS -fno-omit-frame-pointer)

    target_compile_options(keymist_compile_options INTERFACE
        ${KEYMIST_SANITIZER_COMPILE_FLAGS})
    target_link_options(keymist_compile_options INTERFACE
        ${KEYMIST_SANITIZER_LINK_FLAGS})

    message(STATUS
        "Keymist sanitizers enabled: ${KEYMIST_SANITIZER_LINK_FLAGS}")
endif()

if(KEYMIST_ENABLE_DEBUG_DIAGNOSTICS)
    # Extra diagnostics are Debug-only; Release keeps its normal output.
    if(MSVC)
        target_compile_options(keymist_compile_options INTERFACE
            "$<$<CONFIG:Debug>:/diagnostics:caret>"
        )
    elseif(KEYMIST_GNU_STYLE_COMPILER)
        target_compile_options(keymist_compile_options INTERFACE
            "$<$<CONFIG:Debug>:-fno-omit-frame-pointer>"
            "$<$<CONFIG:Debug>:-fdiagnostics-show-option>"
        )
    endif()
endif()
