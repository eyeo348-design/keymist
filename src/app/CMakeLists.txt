# Minimal application target used to verify the toolchain and Qt 6 Widgets
# discovery. This is not the editor interface.

qt_add_executable(keymist
    WIN32
    main.cpp
)

target_compile_definitions(keymist PRIVATE
    KEYMIST_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(keymist PRIVATE
    Qt6::Widgets
)

set_target_properties(keymist PROPERTIES
    WIN32_EXECUTABLE TRUE
)
