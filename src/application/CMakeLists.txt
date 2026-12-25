# Keymist application services: Qt-independent coordination between the
# application shell, the project domain, project persistence, and media
# probing.
#
# Services own or borrow explicit dependencies through their constructors. They
# contain no Qt, widgets, JSON, process execution, or domain algorithms of their
# own: they coordinate the existing modules and keep project mutation on the
# owning thread.

add_library(keymist_application STATIC
    include/keymist/application/ApplicationServices.h
    include/keymist/application/ApplicationSettings.h
    include/keymist/application/EditOperationService.h
    include/keymist/application/MediaImportService.h
    include/keymist/application/ProjectSession.h
    include/keymist/application/SettingsDraft.h
    include/keymist/application/TimelineService.h
    include/keymist/application/UndoHistory.h
    src/ApplicationError.h
    src/ApplicationServices.cpp
    src/EditOperationService.cpp
    src/MediaImportService.cpp
    src/ProjectSession.cpp
    src/SettingsDraft.cpp
    src/TimelineService.cpp
    src/UndoHistory.cpp
)

target_include_directories(keymist_application PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_application PUBLIC
    keymist_compile_options
    keymist_core
    keymist_media
    keymist_project
    keymist_project_io
)

set_target_properties(keymist_application PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
