# Keymist source tree.
#
# Core contains the Qt-independent foundations and is always built, including
# when KEYMIST_BUILD_APP is OFF so the tests can exercise it without Qt.
#
# The application executable and the UI module contain the Qt code. Future
# feature modules (media, project, timeline, audio, effects) become their own
# CMake targets and are added here when they have implementation code.
#
# New targets must link `keymist_compile_options` to inherit the shared warning
# settings and the C++20 requirement.

add_subdirectory(core)

if(KEYMIST_BUILD_APP)
    # The UI library depends on core and is built before the executable.
    add_subdirectory(ui)
    add_subdirectory(app)
endif()
