# Third-party dependency discovery for Keymist.
#
# Only dependencies used by enabled targets are searched. Nothing is downloaded
# and no FetchContent is used; dependencies must be installed locally.
#
# Qt is only needed by the application. Configure with
# -DKEYMIST_BUILD_APP=OFF to build tests and toolchain checks on machines
# without Qt.

if(KEYMIST_BUILD_APP)
    find_package(Qt6 6.5 QUIET COMPONENTS Core Gui Widgets)

    if(NOT Qt6_FOUND)
        set(KEYMIST_MISSING_QT_COMPONENTS "")
        foreach(component Core Gui Widgets)
            if(NOT Qt6${component}_FOUND)
                list(APPEND KEYMIST_MISSING_QT_COMPONENTS ${component})
            endif()
        endforeach()
        string(REPLACE ";" ", " KEYMIST_MISSING_QT_COMPONENTS
            "${KEYMIST_MISSING_QT_COMPONENTS}")

        message(FATAL_ERROR
            "Qt 6.5 or newer is required to build the Keymist application, "
            "but it was not found.\n"
            "Missing components: ${KEYMIST_MISSING_QT_COMPONENTS}.\n"
            "Point CMAKE_PREFIX_PATH at the Qt kit (for example "
            "-DCMAKE_PREFIX_PATH=/opt/Qt/6.8.3/gcc_64 or set the "
            "CMAKE_PREFIX_PATH environment variable), or configure with "
            "-DKEYMIST_BUILD_APP=OFF to build only the tests and toolchain "
            "checks.")
    endif()

    message(STATUS "Found Qt ${Qt6_VERSION} (Core, Gui, Widgets)")
endif()

# FFmpeg is not integrated yet. When it is, discover it here and expose an
# imported target (for example FFmpeg::avformat) instead of adding global
# include or link directories. FFmpeg must not be required until a target
# actually uses it.
