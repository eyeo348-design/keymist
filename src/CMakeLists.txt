# Keymist source tree.
#
# The application executable and the UI module currently contain real code.
# Future feature modules (core, media, project, timeline, audio, effects) become
# their own CMake targets and are added here when they have implementation code.
#
# New targets must link `keymist_compile_options` to inherit the shared warning
# settings and the C++20 requirement.

if(KEYMIST_BUILD_APP)
    # The UI library is built before the executable that consumes it.
    add_subdirectory(ui)
    add_subdirectory(app)
endif()
