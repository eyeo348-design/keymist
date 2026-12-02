# Keymist application.
#
# `keymist_lifecycle` is Qt-independent and is built whenever the application or
# the tests are enabled, so its tests can run without Qt. The executable and the
# Qt-specific path adapter are added only when KEYMIST_BUILD_APP is ON.
#
# The executable is the composition root: it owns process startup and the Qt
# application lifecycle, then hands control to the UI module. The editor
# interface (timeline, media library, preview, properties) is implemented in
# later phases.

add_library(keymist_lifecycle STATIC
    application/ApplicationExitCode.h
    application/ApplicationLifecycle.h
    application/ApplicationLifecycle.cpp
    application/ApplicationMetadata.h
    application/ApplicationMetadata.cpp
    application/ApplicationState.h
)

# Private application headers are included as "application/...".
target_include_directories(keymist_lifecycle PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(keymist_lifecycle PUBLIC
    keymist_core
    keymist_compile_options
)

# Metadata is compiled into the library once instead of being repeated in every
# consumer. $<CONFIG> resolves per build configuration.
target_compile_definitions(keymist_lifecycle PRIVATE
    KEYMIST_VERSION="${PROJECT_VERSION}"
    KEYMIST_BUILD_TYPE="$<CONFIG>"
)

# Record the current commit when Git is available. This is optional: a source
# archive without Git still builds, and the metadata reports no commit.
find_package(Git QUIET)

if(Git_FOUND)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short=12 HEAD
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        RESULT_VARIABLE KEYMIST_GIT_RESULT
        OUTPUT_VARIABLE KEYMIST_GIT_COMMIT
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )

    if(NOT KEYMIST_GIT_RESULT EQUAL 0)
        set(KEYMIST_GIT_COMMIT "")
    endif()
else()
    set(KEYMIST_GIT_COMMIT "")
endif()

if(KEYMIST_GIT_COMMIT)
    target_compile_definitions(keymist_lifecycle PRIVATE
        KEYMIST_GIT_COMMIT="${KEYMIST_GIT_COMMIT}"
    )
endif()

set_target_properties(keymist_lifecycle PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

if(KEYMIST_BUILD_APP)
    # Application settings use QSettings, so this target is Qt Core based and
    # exists only when the application is built. It is separate from
    # keymist_lifecycle so the lifecycle and its tests stay Qt-independent.
    add_library(keymist_configuration STATIC
        configuration/ConfigurationService.h
        configuration/ConfigurationService.cpp
    )

    target_include_directories(keymist_configuration PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    target_link_libraries(keymist_configuration PUBLIC
        keymist_core
        keymist_compile_options
        Qt6::Core
    )

    set_target_properties(keymist_configuration PROPERTIES
        POSITION_INDEPENDENT_CODE ON
    )
endif()

if(KEYMIST_BUILD_APP)
    # Qt code generation is scoped to the executable and its UI module so the
    # tests remain buildable without Qt.
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTORCC ON)

    qt_add_executable(keymist
        WIN32
        main.cpp
        application/Application.h
        application/Application.cpp
        application/ApplicationPaths.h
        application/ApplicationPaths.cpp
        logging/QtLogAdapter.h
        logging/QtLogAdapter.cpp
        "${PROJECT_SOURCE_DIR}/resources/resources.qrc"
    )

    target_include_directories(keymist PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    target_link_libraries(keymist PRIVATE
        keymist_configuration
        keymist_lifecycle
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
endif()
