# Minimal application target used to verify the toolchain and Qt 6 Widgets
# discovery. This is not the editor interface.

# Qt code generation is scoped to the application, the only Qt consumer, so
# the tests remain buildable without Qt.
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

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

if(KEYMIST_ENABLE_INSTALL)
    install(TARGETS keymist
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif()
