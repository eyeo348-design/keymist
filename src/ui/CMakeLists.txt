# Keymist Qt 6 Widgets user interface.
#
# This target currently contains the minimal main window. Panels, dialogs,
# widgets, forms, and UI-specific controllers are added here as the editor is
# implemented. Keep domain logic out of this module.

set(CMAKE_AUTOMOC ON)
# AUTOUIC is ready for future .ui files under src/ui/forms/.
set(CMAKE_AUTOUIC ON)

add_library(keymist_ui STATIC
    include/keymist/ui/MainWindow.h
    src/MainWindow.cpp
)

# Public headers are included as "keymist/ui/...".
target_include_directories(keymist_ui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_ui PUBLIC
    keymist_core
    keymist_compile_options
    Qt6::Widgets
)

# Static UI objects may be linked into a future shared library as well as the
# current executable, so keep them position independent on platforms that care.
set_target_properties(keymist_ui PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
