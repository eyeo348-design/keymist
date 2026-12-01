# Keymist desktop application.
#
# The executable is the composition root: it owns process startup and the Qt
# application lifecycle, then hands control to the UI module. The editor
# interface (timeline, media library, preview, properties) is implemented in
# later phases.

# Qt code generation is scoped to the executable and its UI module so the tests
# remain buildable without Qt.
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

qt_add_executable(keymist
    WIN32
    main.cpp
    application/Application.h
    application/Application.cpp
    logging/QtLogAdapter.h
    logging/QtLogAdapter.cpp
    "${PROJECT_SOURCE_DIR}/resources/resources.qrc"
)

# Private application headers are included as "application/...".
target_include_directories(keymist PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_definitions(keymist PRIVATE
    KEYMIST_VERSION="${PROJECT_VERSION}"
    KEYMIST_BUILD_TYPE="$<CONFIG>"
)

target_link_libraries(keymist PRIVATE
    keymist_core
    keymist_ui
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
