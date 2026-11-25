# Minimal application target used to verify the toolchain and Qt 6 Widgets
# discovery. This is not the editor interface.

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

qt_add_executable(keymist
    WIN32
    main.cpp
)

target_compile_definitions(keymist PRIVATE
    KEYMIST_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(keymist PRIVATE
    keymist_compile_options
    Qt6::Widgets
)

set_target_properties(keymist PROPERTIES
    WIN32_EXECUTABLE TRUE
)
