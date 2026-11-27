# Keymist desktop application.
#
# Qt 6 Widgets is the only UI framework. The editor interface (timeline, media
# library, preview, properties) is implemented in later phases; this target
# verifies that the Qt integration is correct.

# Qt code generation is scoped to the application, the only Qt consumer, so the
# tests remain buildable without Qt.
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

qt_add_executable(keymist
    WIN32
    main.cpp
    application/Application.h
    application/Application.cpp
    window/MainWindow.h
    window/MainWindow.cpp
    "${PROJECT_SOURCE_DIR}/resources/resources.qrc"
)

# Project headers are included as "application/..." and "window/...".
target_include_directories(keymist PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_definitions(keymist PRIVATE
    KEYMIST_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(keymist PRIVATE
    keymist_compile_options
    Qt6::Core
    Qt6::Gui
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
