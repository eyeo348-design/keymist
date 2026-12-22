# Keymist commands: Qt-independent command registration and execution.
#
# The target owns command identifiers, metadata, context checks, dynamic
# availability, the command registry, and structured shortcut bindings. It is a
# domain layer: it has no Qt dependency and knows nothing about widgets or
# QAction. The application composition root owns one registry; the UI adapts
# registry entries to Qt actions through keymist_ui.

add_library(keymist_commands STATIC
    include/keymist/commands/CommandCategory.h
    include/keymist/commands/CommandContext.h
    include/keymist/commands/CommandId.h
    include/keymist/commands/CommandMetadata.h
    include/keymist/commands/CommandRegistry.h
    include/keymist/commands/CommandShortcut.h
    src/CommandId.cpp
    src/CommandRegistry.cpp
    src/CommandShortcut.cpp
)

target_include_directories(keymist_commands PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_commands PUBLIC
    keymist_core
    keymist_compile_options
)

set_target_properties(keymist_commands PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
