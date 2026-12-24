# Target-graph architecture boundary checks.
#
# This module writes a small manifest of the production targets and their
# direct/interface link dependencies, then registers a CTest check that reads
# the manifest. It verifies CMake target boundaries rather than scanning
# source text: Qt must stay out of every non-presentation target, Qt Core in
# keymist_configuration must be private, and Qt Widgets may only appear in the
# presentation layer and the executable composition root.

set(KEYMIST_ARCHITECTURE_CHECK_SCRIPT
    "${CMAKE_CURRENT_LIST_DIR}/CheckArchitecture.cmake"
)

function(keymist_write_architecture_manifest manifest_path)
    set(_targets
        keymist_core
        keymist_commands
        keymist_media
        keymist_project
        keymist_project_io
        keymist_application
        keymist_lifecycle
        keymist_configuration
        keymist_ui
        keymist
    )

    set(_content "")
    foreach(_target IN LISTS _targets)
        if(TARGET ${_target})
            string(APPEND _content "${_target}|PRESENT|1\n")

            get_target_property(_links ${_target} LINK_LIBRARIES)
            if(_links)
                foreach(_dep IN LISTS _links)
                    string(APPEND _content "${_target}|LINK|${_dep}\n")
                endforeach()
            endif()

            get_target_property(_iface ${_target} INTERFACE_LINK_LIBRARIES)
            if(_iface)
                foreach(_dep IN LISTS _iface)
                    string(APPEND _content "${_target}|INTERFACE|${_dep}\n")
                endforeach()
            endif()
        endif()
    endforeach()

    file(WRITE "${manifest_path}" "${_content}")
endfunction()

if(KEYMIST_BUILD_TESTS)
    set(KEYMIST_ARCHITECTURE_MANIFEST
        "${CMAKE_BINARY_DIR}/keymist-architecture-manifest.txt"
    )
    keymist_write_architecture_manifest("${KEYMIST_ARCHITECTURE_MANIFEST}")

    add_test(
        NAME keymist_architecture_boundaries
        COMMAND "${CMAKE_COMMAND}"
            "-DKEYMIST_ARCHITECTURE_MANIFEST=${KEYMIST_ARCHITECTURE_MANIFEST}"
            -P "${KEYMIST_ARCHITECTURE_CHECK_SCRIPT}"
    )
endif()
