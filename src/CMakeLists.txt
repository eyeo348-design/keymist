# Keymist source tree.
#
# Version 0.1.0 contains the application entry point only. Future feature
# modules (core, media, timeline, effects, audio, project, ui) become their own
# CMake targets and are added here as they are implemented.
#
# New targets must link `keymist_compile_options` to inherit the shared warning
# settings and the C++20 requirement.

if(KEYMIST_BUILD_APP)
    add_subdirectory(app)
endif()
