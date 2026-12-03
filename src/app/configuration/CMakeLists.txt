# Application settings: the Qt Core configuration service and the non-visual
# draft model used by the settings dialog. This target is created before the UI
# module so the dialog can depend on it without the executable owning widgets.

add_library(keymist_configuration STATIC
    ConfigurationService.h
    ConfigurationService.cpp
    SettingsDraft.h
    SettingsDraft.cpp
)

# Public includes keep the "configuration/..." and "application/..." prefixes
# used by the rest of the application.
target_include_directories(keymist_configuration PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)

target_link_libraries(keymist_configuration PUBLIC
    keymist_core
    keymist_compile_options
    Qt6::Core
)

set_target_properties(keymist_configuration PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
