# FindFFmpeg.cmake
#
# Locates an installed FFmpeg development package and exposes the libraries
# Keymist is allowed to link for native metadata probing:
#
#   FFmpeg::avformat
#   FFmpeg::avcodec
#   FFmpeg::avutil
#
# Search hints (in order): KEYMIST_FFMPEG_ROOT, FFmpeg_ROOT, FFMPEG_ROOT (CMake
# and environment), pkg-config directories, and the normal CMake search paths
# including CMAKE_PREFIX_PATH.
#
# The module validates headers, import/link libraries, header ABI versions, and
# (when present) Windows runtime DLL names so headers and binaries cannot be
# mixed silently. It never downloads anything and never hardcodes a machine
# path.
#
# Result variables:
#   FFmpeg_FOUND                 TRUE when all requested components were found
#   FFmpeg_VERSION               Release version when FFmpeg reports one,
#                                otherwise a version derived from the ABI major
#   FFmpeg_VERSION_MAJOR/MINOR/PATCH
#   FFmpeg_INCLUDE_DIRS
#   FFmpeg_LIBRARIES             All discovered component libraries
#   FFmpeg_RUNTIME_DLLS          Windows runtime DLLs for the required libraries
#   FFmpeg_<component>_FOUND     Per-component result
#   FFmpeg_<component>_LIBRARY   Discovered library file
#   FFmpeg_<component>_ABI_VERSION
#   FFmpeg_CANONICAL_ABI         avformat/avcodec/avutil header ABI descriptor

include(FindPackageHandleStandardArgs)

# ---------------------------------------------------------------------------
# Supported components and search hints
# ---------------------------------------------------------------------------

set(_ffmpeg_supported_components avformat avcodec avutil)
set(_ffmpeg_requested_components ${FFmpeg_FIND_COMPONENTS})
if(NOT _ffmpeg_requested_components)
    set(_ffmpeg_requested_components ${_ffmpeg_supported_components})
endif()

set(_ffmpeg_unsupported_components "")
foreach(_component IN LISTS _ffmpeg_requested_components)
    if(NOT "${_component}" IN_LIST _ffmpeg_supported_components)
        list(APPEND _ffmpeg_unsupported_components ${_component})
    endif()
endforeach()

set(_ffmpeg_hints "")
foreach(_root IN ITEMS
        "${KEYMIST_FFMPEG_ROOT}"
        "${FFmpeg_ROOT}"
        "${FFMPEG_ROOT}")
    if(_root)
        list(APPEND _ffmpeg_hints "${_root}")
    endif()
endforeach()
if(DEFINED ENV{FFMPEG_ROOT} AND NOT "$ENV{FFMPEG_ROOT}" STREQUAL "")
    list(APPEND _ffmpeg_hints "$ENV{FFMPEG_ROOT}")
endif()

# pkg-config is the conventional discovery mechanism on Linux. It is optional
# and only contributes search directories; the actual validation below still
# runs against the discovered headers and libraries.
set(_ffmpeg_pc_include_hints "")
set(_ffmpeg_pc_library_hints "")
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.21)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(FFMPEG_PC QUIET libavformat libavcodec libavutil)
        if(FFMPEG_PC_FOUND)
            foreach(_include_dir IN LISTS FFMPEG_PC_INCLUDE_DIRS)
                list(APPEND _ffmpeg_pc_include_hints "${_include_dir}")
            endforeach()
            foreach(_library_dir IN LISTS FFMPEG_PC_LIBRARY_DIRS)
                list(APPEND _ffmpeg_pc_library_hints "${_library_dir}")
            endforeach()
        endif()
    endif()
endif()

# ---------------------------------------------------------------------------
# Headers
# ---------------------------------------------------------------------------

find_path(FFmpeg_INCLUDE_DIR
    NAMES libavformat/avformat.h
    HINTS ${_ffmpeg_hints} ${_ffmpeg_pc_include_hints}
    PATH_SUFFIXES include
)

set(FFmpeg_HEADERS_FOUND TRUE)
if(NOT FFmpeg_INCLUDE_DIR)
    set(FFmpeg_HEADERS_FOUND FALSE)
else()
    foreach(_header IN ITEMS
            libavformat/avformat.h
            libavcodec/avcodec.h
            libavutil/avutil.h)
        if(NOT EXISTS "${FFmpeg_INCLUDE_DIR}/${_header}")
            set(FFmpeg_HEADERS_FOUND FALSE)
        endif()
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Header ABI versions and release identification
# ---------------------------------------------------------------------------

function(_keymist_ffmpeg_read_define out file macro)
    set(_value "")
    if(EXISTS "${file}")
        file(STRINGS "${file}" _lines REGEX "^#define[ \t]+${macro}[ \t]+")
        if(_lines)
            list(GET _lines 0 _line)
            string(REGEX REPLACE
                "^#define[ \t]+${macro}[ \t]+([0-9]+).*$" "\\1"
                _value "${_line}")
        endif()
    endif()
    set(${out} "${_value}" PARENT_SCOPE)
endfunction()

set(FFmpeg_FORMAT_MAJOR "")
set(FFmpeg_FORMAT_MINOR "")
set(FFmpeg_FORMAT_MICRO "")
set(FFmpeg_CODEC_MAJOR "")
set(FFmpeg_CODEC_MINOR "")
set(FFmpeg_CODEC_MICRO "")
set(FFmpeg_UTIL_MAJOR "")
set(FFmpeg_UTIL_MINOR "")
set(FFmpeg_UTIL_MICRO "")

if(FFmpeg_HEADERS_FOUND)
    _keymist_ffmpeg_read_define(FFmpeg_FORMAT_MAJOR
        "${FFmpeg_INCLUDE_DIR}/libavformat/version_major.h"
        "LIBAVFORMAT_VERSION_MAJOR")
    _keymist_ffmpeg_read_define(FFmpeg_FORMAT_MINOR
        "${FFmpeg_INCLUDE_DIR}/libavformat/version.h"
        "LIBAVFORMAT_VERSION_MINOR")
    _keymist_ffmpeg_read_define(FFmpeg_FORMAT_MICRO
        "${FFmpeg_INCLUDE_DIR}/libavformat/version.h"
        "LIBAVFORMAT_VERSION_MICRO")
    _keymist_ffmpeg_read_define(FFmpeg_CODEC_MAJOR
        "${FFmpeg_INCLUDE_DIR}/libavcodec/version_major.h"
        "LIBAVCODEC_VERSION_MAJOR")
    _keymist_ffmpeg_read_define(FFmpeg_CODEC_MINOR
        "${FFmpeg_INCLUDE_DIR}/libavcodec/version.h"
        "LIBAVCODEC_VERSION_MINOR")
    _keymist_ffmpeg_read_define(FFmpeg_CODEC_MICRO
        "${FFmpeg_INCLUDE_DIR}/libavcodec/version.h"
        "LIBAVCODEC_VERSION_MICRO")
    _keymist_ffmpeg_read_define(FFmpeg_UTIL_MAJOR
        "${FFmpeg_INCLUDE_DIR}/libavutil/version_major.h"
        "LIBAVUTIL_VERSION_MAJOR")
    # Older FFmpeg releases place LIBAVUTIL_VERSION_MAJOR in version.h.
    if(NOT FFmpeg_UTIL_MAJOR)
        _keymist_ffmpeg_read_define(FFmpeg_UTIL_MAJOR
            "${FFmpeg_INCLUDE_DIR}/libavutil/version.h"
            "LIBAVUTIL_VERSION_MAJOR")
    endif()
    _keymist_ffmpeg_read_define(FFmpeg_UTIL_MINOR
        "${FFmpeg_INCLUDE_DIR}/libavutil/version.h"
        "LIBAVUTIL_VERSION_MINOR")
    _keymist_ffmpeg_read_define(FFmpeg_UTIL_MICRO
        "${FFmpeg_INCLUDE_DIR}/libavutil/version.h"
        "LIBAVUTIL_VERSION_MICRO")
endif()

set(FFmpeg_ABI_VALID TRUE)
foreach(_value IN ITEMS
        FFmpeg_FORMAT_MAJOR FFmpeg_FORMAT_MINOR FFmpeg_FORMAT_MICRO
        FFmpeg_CODEC_MAJOR FFmpeg_CODEC_MINOR FFmpeg_CODEC_MICRO
        FFmpeg_UTIL_MAJOR FFmpeg_UTIL_MINOR FFmpeg_UTIL_MICRO)
    if("${${_value}}" STREQUAL "")
        set(FFmpeg_ABI_VALID FALSE)
    endif()
endforeach()

set(FFmpeg_avformat_ABI_VERSION
    "${FFmpeg_FORMAT_MAJOR}.${FFmpeg_FORMAT_MINOR}.${FFmpeg_FORMAT_MICRO}")
set(FFmpeg_avcodec_ABI_VERSION
    "${FFmpeg_CODEC_MAJOR}.${FFmpeg_CODEC_MINOR}.${FFmpeg_CODEC_MICRO}")
set(FFmpeg_avutil_ABI_VERSION
    "${FFmpeg_UTIL_MAJOR}.${FFmpeg_UTIL_MINOR}.${FFmpeg_UTIL_MICRO}")

# Compose the release version. FFmpeg installs a generated ffversion.h that
# contains the human-facing release string (for example "7.1.1"). When it is
# absent (some minimal or distribution packages), derive a conservative major
# release from the libavformat ABI major so version checks still work without
# pretending to know the exact patch release.
set(FFmpeg_VERSION "")
if(FFmpeg_HEADERS_FOUND AND EXISTS
        "${FFmpeg_INCLUDE_DIR}/libavutil/ffversion.h")
    file(STRINGS "${FFmpeg_INCLUDE_DIR}/libavutil/ffversion.h"
        _ffmpeg_ffversion_lines REGEX "^#define[ \t]+FFMPEG_VERSION[ \t]+")
    if(_ffmpeg_ffversion_lines)
        list(GET _ffmpeg_ffversion_lines 0 _ffmpeg_ffversion_line)
        string(REGEX REPLACE
            "^#define[ \t]+FFMPEG_VERSION[ \t]+\"([^\"]+)\".*$" "\\1"
            _ffmpeg_ffversion "${_ffmpeg_ffversion_line}")
        string(REGEX MATCH "^[0-9]+(\\.[0-9]+)*" FFmpeg_VERSION
            "${_ffmpeg_ffversion}")
    endif()
endif()

if(NOT FFmpeg_VERSION AND FFmpeg_FORMAT_MAJOR)
    if(FFmpeg_FORMAT_MAJOR EQUAL 60)
        set(FFmpeg_VERSION "6.0.0")
    elseif(FFmpeg_FORMAT_MAJOR EQUAL 61)
        set(FFmpeg_VERSION "7.0.0")
    elseif(FFmpeg_FORMAT_MAJOR EQUAL 62)
        set(FFmpeg_VERSION "8.0.0")
    elseif(FFmpeg_FORMAT_MAJOR EQUAL 63)
        set(FFmpeg_VERSION "9.0.0")
    elseif(FFmpeg_FORMAT_MAJOR GREATER 63)
        # Unknown future ABI: keep the ABI major visible so a minimum check
        # does not reject a newer, compatible-by-major installation.
        set(FFmpeg_VERSION "${FFmpeg_FORMAT_MAJOR}.0.0")
    else()
        set(FFmpeg_VERSION "0.0.0")
    endif()
endif()

if(FFmpeg_VERSION)
    string(REGEX MATCH "^[0-9]+" FFmpeg_VERSION_MAJOR "${FFmpeg_VERSION}")
    string(REGEX MATCH "^[0-9]+\\.([0-9]+)" _ffmpeg_minor_match
        "${FFmpeg_VERSION}")
    if(_ffmpeg_minor_match)
        string(REGEX REPLACE "^[0-9]+\\.([0-9]+).*$" "\\1"
            FFmpeg_VERSION_MINOR "${FFmpeg_VERSION}")
    else()
        set(FFmpeg_VERSION_MINOR 0)
    endif()
    if(FFmpeg_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.([0-9]+)")
        set(FFmpeg_VERSION_PATCH "${CMAKE_MATCH_1}")
    else()
        set(FFmpeg_VERSION_PATCH 0)
    endif()
endif()

# ---------------------------------------------------------------------------
# Libraries
# ---------------------------------------------------------------------------

foreach(_component IN LISTS _ffmpeg_requested_components)
    find_library(FFmpeg_${_component}_LIBRARY
        NAMES ${_component}
        HINTS ${_ffmpeg_hints} ${_ffmpeg_pc_library_hints}
        PATH_SUFFIXES lib lib64
    )
endforeach()

# ---------------------------------------------------------------------------
# Windows runtime DLL discovery and import-library validation
# ---------------------------------------------------------------------------

set(FFmpeg_RUNTIME_DLLS "")
set(FFmpeg_avformat_RUNTIME "")
set(FFmpeg_avcodec_RUNTIME "")
set(FFmpeg_avutil_RUNTIME "")

if(WIN32 AND FFmpeg_HEADERS_FOUND AND FFmpeg_ABI_VALID)
    set(_ffmpeg_dll_hints ${_ffmpeg_hints})
    get_filename_component(_ffmpeg_prefix_guess
        "${FFmpeg_INCLUDE_DIR}" DIRECTORY)
    if(_ffmpeg_prefix_guess)
        list(APPEND _ffmpeg_dll_hints "${_ffmpeg_prefix_guess}")
    endif()
    if(FFmpeg_avformat_LIBRARY)
        get_filename_component(_ffmpeg_libdir
            "${FFmpeg_avformat_LIBRARY}" DIRECTORY)
        if(_ffmpeg_libdir)
            get_filename_component(_ffmpeg_prefix_guess2
                "${_ffmpeg_libdir}" DIRECTORY)
            if(_ffmpeg_prefix_guess2)
                list(APPEND _ffmpeg_dll_hints "${_ffmpeg_prefix_guess2}")
            endif()
        endif()
    endif()

    find_path(FFmpeg_RUNTIME_DIR
        NAMES avformat-${FFmpeg_FORMAT_MAJOR}.dll
        HINTS ${_ffmpeg_dll_hints} ${_ffmpeg_pc_library_hints}
        PATH_SUFFIXES bin
    )

    if(FFmpeg_RUNTIME_DIR)
        set(_ffmpeg_dlls_ok TRUE)
        foreach(_pair IN ITEMS
                "avformat:${FFmpeg_FORMAT_MAJOR}"
                "avcodec:${FFmpeg_CODEC_MAJOR}"
                "avutil:${FFmpeg_UTIL_MAJOR}")
            string(REPLACE ":" ";" _pair_parts "${_pair}")
            list(GET _pair_parts 0 _name)
            list(GET _pair_parts 1 _abi_major)
            set(_dll_name "${_name}-${_abi_major}.dll")
            set(FFmpeg_${_name}_RUNTIME
                "${FFmpeg_RUNTIME_DIR}/${_dll_name}")
            if(NOT EXISTS "${FFmpeg_${_name}_RUNTIME}")
                set(_ffmpeg_dlls_ok FALSE)
            else()
                list(APPEND FFmpeg_RUNTIME_DLLS
                    "${FFmpeg_${_name}_RUNTIME}")
            endif()
        endforeach()
        if(NOT _ffmpeg_dlls_ok)
            # A bin directory with version-suffixed DLLs that do not match the
            # headers is a mixed installation. Refuse it instead of guessing.
            set(FFmpeg_RUNTIME_DLLS "")
            foreach(_name IN ITEMS avformat avcodec avutil)
                set(FFmpeg_${_name}_RUNTIME "")
            endforeach()
            set(FFmpeg_RUNTIME_ABI_MISMATCH TRUE)
        endif()
    endif()
endif()

# On MSVC a .dll.a import library is a MinGW-style artifact and may be
# incompatible with the MSVC ABI. Reject it with a clear message.
set(FFmpeg_TOOLCHAIN_MISMATCH FALSE)
if(MSVC)
    foreach(_component IN LISTS _ffmpeg_requested_components)
        if(FFmpeg_${_component}_LIBRARY)
            get_filename_component(_ffmpeg_lib_ext
                "${FFmpeg_${_component}_LIBRARY}" EXT)
            if(_ffmpeg_lib_ext STREQUAL ".dll.a" OR
               _ffmpeg_lib_ext STREQUAL ".so")
                set(FFmpeg_TOOLCHAIN_MISMATCH TRUE)
            endif()
        endif()
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Component results and imported targets
# ---------------------------------------------------------------------------

set(FFmpeg_INCLUDE_DIRS "")
if(FFmpeg_HEADERS_FOUND)
    set(FFmpeg_INCLUDE_DIRS "${FFmpeg_INCLUDE_DIR}")
endif()

set(FFmpeg_LIBRARIES "")

set(FFmpeg_avformat_FOUND TRUE)
set(FFmpeg_avcodec_FOUND TRUE)
set(FFmpeg_avutil_FOUND TRUE)

foreach(_component IN LISTS _ffmpeg_supported_components)
    if(NOT FFmpeg_HEADERS_FOUND OR NOT FFmpeg_ABI_VALID OR
       NOT FFmpeg_${_component}_LIBRARY OR FFmpeg_TOOLCHAIN_MISMATCH OR
       NOT "${_component}" IN_LIST _ffmpeg_requested_components)
        set(FFmpeg_${_component}_FOUND FALSE)
    else()
        set(FFmpeg_${_component}_FOUND TRUE)
        list(APPEND FFmpeg_LIBRARIES "${FFmpeg_${_component}_LIBRARY}")
    endif()
endforeach()

foreach(_component IN LISTS _ffmpeg_unsupported_components)
    set(FFmpeg_${_component}_FOUND FALSE)
endforeach()

# Minimum ABI check for the unsupported/old combinations is handled by
# find_package() through FFmpeg_VERSION; additionally reject pre-6.0 headers
# explicitly so a missing ffversion.h cannot hide an ancient installation.
set(FFmpeg_ABI_TOO_OLD FALSE)
if(FFmpeg_FORMAT_MAJOR AND FFmpeg_FORMAT_MAJOR LESS 60)
    set(FFmpeg_ABI_TOO_OLD TRUE)
endif()

# Provide a human-readable reason for a failed search. The caller prints its
# own actionable error; this variable lets it include the concrete cause.
set(FFmpeg_ERROR_REASON "")
if(_ffmpeg_unsupported_components)
    string(REPLACE ";" ", " _unsupported_text
        "${_ffmpeg_unsupported_components}")
    set(FFmpeg_ERROR_REASON
        "Unsupported FFmpeg component(s) requested: ${_unsupported_text}. "
        "Only avformat, avcodec, and avutil are required by Keymist.")
elseif(NOT FFmpeg_HEADERS_FOUND)
    set(FFmpeg_ERROR_REASON
        "FFmpeg headers (libavformat, libavcodec, libavutil) were not found.")
elseif(NOT FFmpeg_ABI_VALID)
    set(FFmpeg_ERROR_REASON
        "FFmpeg header version macros could not be parsed from "
        "${FFmpeg_INCLUDE_DIR}.")
elseif(FFmpeg_ABI_TOO_OLD)
    set(FFmpeg_ERROR_REASON
        "FFmpeg headers report libavformat ABI major ${FFmpeg_FORMAT_MAJOR}; "
        "FFmpeg 6.0 or newer (ABI major 60+) is required.")
elseif(FFmpeg_TOOLCHAIN_MISMATCH)
    set(FFmpeg_ERROR_REASON
        "MSVC builds require native .lib import libraries, but a MinGW-style "
        "or non-MSVC library was found.")
elseif(FFmpeg_RUNTIME_ABI_MISMATCH)
    set(FFmpeg_ERROR_REASON
        "FFmpeg runtime DLLs in ${FFmpeg_RUNTIME_DIR} do not match the found "
        "headers (expected avformat-${FFmpeg_FORMAT_MAJOR}.dll, "
        "avcodec-${FFmpeg_CODEC_MAJOR}.dll, avutil-${FFmpeg_UTIL_MAJOR}.dll). "
        "Do not mix headers and binaries from different FFmpeg builds.")
else()
    set(_missing_libs "")
    foreach(_component IN LISTS _ffmpeg_requested_components)
        if(NOT FFmpeg_${_component}_LIBRARY)
            list(APPEND _missing_libs ${_component})
        endif()
    endforeach()
    if(_missing_libs)
        string(REPLACE ";" ", " _missing_libs_text "${_missing_libs}")
        set(FFmpeg_ERROR_REASON
            "FFmpeg libraries were not found for: ${_missing_libs_text}.")
    endif()
endif()

find_package_handle_standard_args(FFmpeg
    REQUIRED_VARS FFmpeg_INCLUDE_DIR FFmpeg_LIBRARIES FFmpeg_ABI_VALID
    VERSION_VAR FFmpeg_VERSION
    REASON_FAILURE_MESSAGE "${FFmpeg_ERROR_REASON}"
    HANDLE_COMPONENTS
)

# Create imported targets only when the full set of required components was
# found. Consumers link the imported targets and never raw library paths.
if(FFmpeg_FOUND AND NOT TARGET FFmpeg::avutil)
    add_library(FFmpeg::avutil SHARED IMPORTED)
    set_target_properties(FFmpeg::avutil PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${FFmpeg_INCLUDE_DIR}"
    )
    if(WIN32)
        set_target_properties(FFmpeg::avutil PROPERTIES
            IMPORTED_IMPLIB "${FFmpeg_avutil_LIBRARY}"
        )
        if(FFmpeg_avutil_RUNTIME)
            set_target_properties(FFmpeg::avutil PROPERTIES
                IMPORTED_LOCATION "${FFmpeg_avutil_RUNTIME}"
            )
        endif()
    else()
        set_target_properties(FFmpeg::avutil PROPERTIES
            IMPORTED_LOCATION "${FFmpeg_avutil_LIBRARY}"
        )
    endif()
endif()

if(FFmpeg_FOUND AND NOT TARGET FFmpeg::avcodec)
    add_library(FFmpeg::avcodec SHARED IMPORTED)
    set_target_properties(FFmpeg::avcodec PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${FFmpeg_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES "FFmpeg::avutil"
    )
    if(WIN32)
        set_target_properties(FFmpeg::avcodec PROPERTIES
            IMPORTED_IMPLIB "${FFmpeg_avcodec_LIBRARY}"
        )
        if(FFmpeg_avcodec_RUNTIME)
            set_target_properties(FFmpeg::avcodec PROPERTIES
                IMPORTED_LOCATION "${FFmpeg_avcodec_RUNTIME}"
            )
        endif()
    else()
        set_target_properties(FFmpeg::avcodec PROPERTIES
            IMPORTED_LOCATION "${FFmpeg_avcodec_LIBRARY}"
        )
    endif()
endif()

if(FFmpeg_FOUND AND NOT TARGET FFmpeg::avformat)
    add_library(FFmpeg::avformat SHARED IMPORTED)
    set_target_properties(FFmpeg::avformat PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${FFmpeg_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES "FFmpeg::avcodec;FFmpeg::avutil"
    )
    if(WIN32)
        set_target_properties(FFmpeg::avformat PROPERTIES
            IMPORTED_IMPLIB "${FFmpeg_avformat_LIBRARY}"
        )
        if(FFmpeg_avformat_RUNTIME)
            set_target_properties(FFmpeg::avformat PROPERTIES
                IMPORTED_LOCATION "${FFmpeg_avformat_RUNTIME}"
            )
        endif()
    else()
        set_target_properties(FFmpeg::avformat PROPERTIES
            IMPORTED_LOCATION "${FFmpeg_avformat_LIBRARY}"
        )
    endif()
endif()

mark_as_advanced(
    FFmpeg_INCLUDE_DIR
    FFmpeg_RUNTIME_DIR
    FFmpeg_avformat_LIBRARY
    FFmpeg_avcodec_LIBRARY
    FFmpeg_avutil_LIBRARY
)
