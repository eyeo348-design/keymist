# Keymist Qt 6 Widgets user interface.
#
# This target contains the main window and the application settings dialog.
# Panels, widgets, forms, and UI-specific controllers are added here as the
# editor is implemented. Keep domain logic out of this module; the dialog edits
# the Qt-free SettingsDraft model from keymist_application and talks only to
# the ApplicationSettingsGateway contract, never to QSettings or the concrete
# configuration infrastructure.
#
# Qt Widgets is a public usage requirement because the public UI headers derive
# from Qt widget types. Every non-presentation target stays free of Qt.

set(CMAKE_AUTOMOC ON)
# AUTOUIC is ready for future .ui files under src/ui/forms/.
set(CMAKE_AUTOUIC ON)

add_library(keymist_ui STATIC
    include/keymist/ui/CommandAction.h
    include/keymist/ui/Icons.h
    include/keymist/ui/Localization.h
    include/keymist/ui/MainWindow.h
    include/keymist/ui/MediaImportDialog.h
    include/keymist/ui/SettingsDialog.h
    include/keymist/ui/Theme.h
    include/keymist/ui/WelcomeDialog.h
    include/keymist/ui/Workspace.h
    src/CommandAction.cpp
    src/Icons.cpp
    src/Localization.cpp
    src/MainWindow.cpp
    src/MediaImportDialog.cpp
    src/SettingsDialog.cpp
    src/Theme.cpp
    src/WelcomeDialog.cpp
    src/Workspace.cpp
)

# Public headers are included as "keymist/ui/...".
target_include_directories(keymist_ui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_ui
    PUBLIC
        keymist_commands
        keymist_compile_options
        Qt6::Widgets
    PRIVATE
        keymist_application
        keymist_core
)

# Static UI objects may be linked into a future shared library as well as the
# current executable, so keep them position independent on platforms that care.
set_target_properties(keymist_ui PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
