# Keymist source tree.
#
# Core contains the Qt-independent foundations and is always built, including
# when KEYMIST_BUILD_APP is OFF so the tests can exercise it without Qt.
#
# The UI module contains Qt code and is built before the application executable.
# The application directory provides both the Qt executable and the
# Qt-independent lifecycle library used by tests, so it is added when either is
# enabled. The executable itself is guarded by KEYMIST_BUILD_APP.
#
# Future feature modules (media, project, timeline, audio, effects) become their
# own CMake targets and are added here when they have implementation code.
#
# New targets must link `keymist_compile_options` to inherit the shared warning
# settings and the C++20 requirement.

add_subdirectory(core)
add_subdirectory(commands)
add_subdirectory(media)
add_subdirectory(project)
add_subdirectory(project_io)
add_subdirectory(application)

if(KEYMIST_BUILD_APP)
    add_subdirectory(app/configuration)
    add_subdirectory(ui)
endif()

if(KEYMIST_BUILD_APP OR KEYMIST_BUILD_TESTS)
    add_subdirectory(app)
endif()
