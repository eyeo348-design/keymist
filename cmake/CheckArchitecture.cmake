# CTest script that verifies the generated Keymist target dependency manifest.
#
# Run with:
#   cmake -DKEYMIST_ARCHITECTURE_MANIFEST=<path> -P cmake/CheckArchitecture.cmake

cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED KEYMIST_ARCHITECTURE_MANIFEST)
    message(FATAL_ERROR "KEYMIST_ARCHITECTURE_MANIFEST is not defined")
endif()

if(NOT EXISTS "${KEYMIST_ARCHITECTURE_MANIFEST}")
    message(FATAL_ERROR
        "Architecture manifest does not exist: ${KEYMIST_ARCHITECTURE_MANIFEST}")
endif()

file(READ "${KEYMIST_ARCHITECTURE_MANIFEST}" _manifest)
string(REPLACE "\r\n" "\n" _manifest "${_manifest}")
string(REPLACE "\n" ";" _lines "${_manifest}")

set(_present_targets "")

foreach(_line IN LISTS _lines)
    if(_line STREQUAL "")
        continue()
    endif()

    string(REPLACE "|" ";" _parts "${_line}")
    list(LENGTH _parts _part_count)

    if(NOT _part_count EQUAL 3)
        message(FATAL_ERROR "Malformed architecture manifest line: ${_line}")
    endif()

    list(GET _parts 0 _target)
    list(GET _parts 1 _kind)
    list(GET _parts 2 _value)

    if(_kind STREQUAL "PRESENT")
        list(APPEND _present_targets "${_target}")
    elseif(_kind STREQUAL "LINK")
        list(APPEND "KEYMIST_LINK_${_target}" "${_value}")
    elseif(_kind STREQUAL "INTERFACE")
        list(APPEND "KEYMIST_INTERFACE_${_target}" "${_value}")
    else()
        message(FATAL_ERROR
            "Unknown architecture manifest record kind '${_kind}'")
    endif()
endforeach()

function(keymist_unwrap_link_only out input)
    set(_value "${input}")
    string(FIND "${_value}" "$<LINK_ONLY:" _position)

    if(_position EQUAL 0 AND _value MATCHES ">$")
        string(LENGTH "$<LINK_ONLY:" _prefix_length)
        string(LENGTH "${_value}" _total_length)
        math(EXPR _inner_length
            "${_total_length} - ${_prefix_length} - 1")
        string(SUBSTRING "${_value}" ${_prefix_length}
            ${_inner_length} _value)
    endif()

    set(${out} "${_value}" PARENT_SCOPE)
endfunction()

# Link-visible dependencies, including link-only propagation from private
# dependencies of static libraries.
function(keymist_get_link_dependencies out target)
    set(_result "")

    foreach(_dep IN LISTS KEYMIST_LINK_${target} KEYMIST_INTERFACE_${target})
        if(_dep STREQUAL "")
            continue()
        endif()

        keymist_unwrap_link_only(_dep "${_dep}")
        list(APPEND _result "${_dep}")
    endforeach()

    set(${out} "${_result}" PARENT_SCOPE)
endfunction()

# Compile-visible interface dependencies. LINK_ONLY entries propagate link
# libraries but not include directories, compile definitions, or Qt types, so
# they are deliberately excluded here.
function(keymist_get_compile_interface_dependencies out target)
    set(_result "")

    foreach(_dep IN LISTS KEYMIST_INTERFACE_${target})
        if(_dep STREQUAL "")
            continue()
        endif()

        string(FIND "${_dep}" "$<LINK_ONLY:" _position)
        if(_position EQUAL 0)
            continue()
        endif()

        keymist_unwrap_link_only(_dep "${_dep}")
        list(APPEND _result "${_dep}")
    endforeach()

    set(${out} "${_result}" PARENT_SCOPE)
endfunction()

function(keymist_check_dependencies target allowed_keymist
         allowed_qt_link allowed_qt_compile)
    if(NOT "${target}" IN_LIST _present_targets)
        return()
    endif()

    keymist_get_link_dependencies(_link_deps ${target})
    keymist_get_compile_interface_dependencies(_compile_deps ${target})

    foreach(_dep IN LISTS _link_deps)
        if(_dep MATCHES "^keymist_")
            if(NOT _dep IN_LIST allowed_keymist)
                message(FATAL_ERROR
                    "Architecture violation: ${target} depends on "
                    "disallowed Keymist target '${_dep}'")
            endif()
        elseif(_dep MATCHES "^Qt6::")
            if(NOT _dep IN_LIST allowed_qt_link)
                message(FATAL_ERROR
                    "Architecture violation: ${target} links disallowed Qt "
                    "target '${_dep}'")
            endif()
        endif()
    endforeach()

    foreach(_dep IN LISTS _compile_deps)
        if(_dep MATCHES "^keymist_")
            if(NOT _dep IN_LIST allowed_keymist)
                message(FATAL_ERROR
                    "Architecture violation: ${target} exposes disallowed "
                    "Keymist interface dependency '${_dep}'")
            endif()
        elseif(_dep MATCHES "^Qt6::")
            if(NOT _dep IN_LIST allowed_qt_compile)
                message(FATAL_ERROR
                    "Architecture violation: ${target} exposes Qt "
                    "compile/interface dependency '${_dep}'")
            endif()
        endif()
    endforeach()
endfunction()

function(keymist_require_target target)
    if(NOT "${target}" IN_LIST _present_targets)
        message(FATAL_ERROR
            "Architecture manifest is missing required target '${target}'")
    endif()
endfunction()

function(keymist_require_link_dependency target dependency)
    keymist_get_link_dependencies(_link_deps ${target})

    if(NOT "${dependency}" IN_LIST _link_deps)
        message(FATAL_ERROR
            "Architecture violation: ${target} must link '${dependency}'")
    endif()
endfunction()

function(keymist_require_compile_dependency target dependency)
    keymist_get_compile_interface_dependencies(_compile_deps ${target})

    if(NOT "${dependency}" IN_LIST _compile_deps)
        message(FATAL_ERROR
            "Architecture violation: ${target} must expose '${dependency}' "
            "as a compile/interface dependency")
    endif()
endfunction()

# All production libraries that must remain independent of Qt.
foreach(_target IN ITEMS
        keymist_core
        keymist_commands
        keymist_media
        keymist_project
        keymist_project_io
        keymist_application
        keymist_lifecycle)
    keymist_require_target(${_target})
endforeach()

keymist_check_dependencies(keymist_core
    "keymist_compile_options" "" "")
keymist_check_dependencies(keymist_commands
    "keymist_core;keymist_compile_options" "" "")
keymist_check_dependencies(keymist_media
    "keymist_core;keymist_compile_options" "" "")
keymist_check_dependencies(keymist_project
    "keymist_core;keymist_media;keymist_compile_options" "" "")
keymist_check_dependencies(keymist_project_io
    "keymist_core;keymist_media;keymist_project;keymist_compile_options" "" "")
keymist_check_dependencies(keymist_application
    "keymist_core;keymist_media;keymist_project;keymist_project_io;keymist_compile_options" "" "")
keymist_check_dependencies(keymist_lifecycle
    "keymist_core;keymist_commands;keymist_compile_options" "" "")

# Infrastructure adapter: Qt Core is allowed only as a private dependency, so
# its public headers and compile interface stay Qt-free.
if("keymist_configuration" IN_LIST _present_targets)
    keymist_check_dependencies(keymist_configuration
        "keymist_application;keymist_core;keymist_compile_options"
        "Qt6::Core" "")
    keymist_require_link_dependency(keymist_configuration "Qt6::Core")
endif()

# Presentation: the only library allowed to expose Qt Widgets.
if("keymist_ui" IN_LIST _present_targets)
    keymist_check_dependencies(keymist_ui
        "keymist_application;keymist_commands;keymist_core;keymist_compile_options"
        "Qt6::Widgets" "Qt6::Widgets")
    keymist_require_link_dependency(keymist_ui "Qt6::Widgets")
    keymist_require_compile_dependency(keymist_ui "Qt6::Widgets")
endif()

# Executable composition root: may link presentation and infrastructure. It
# links the presentation layer, so Qt Widgets and the Qt targets it transitively
# brings with it (Qt Core and Qt Gui) are allowed here; lower layers remain
# Qt-free and are checked by their own entries above.
if("keymist" IN_LIST _present_targets)
    keymist_require_target(keymist_configuration)
    keymist_require_target(keymist_ui)
    keymist_check_dependencies(keymist
        "keymist_application;keymist_commands;keymist_configuration;keymist_core;keymist_lifecycle;keymist_ui;keymist_compile_options"
        "Qt6::Core;Qt6::Gui;Qt6::Widgets" "")
    keymist_require_link_dependency(keymist "Qt6::Widgets")
endif()

list(JOIN _present_targets ", " _targets_text)
message(STATUS "Architecture boundaries verified for: ${_targets_text}")
