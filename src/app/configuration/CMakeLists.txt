# Application settings: the Qt Core configuration infrastructure adapter and
# the Qt-free settings workflow.
#
# The gateway contract and the editable SettingsDraft model live in
# keymist_application. This target implements the contract with QSettings and
# keeps Qt Core private: its public headers expose no Qt types or include dirs.

add_library(keymist_configuration STATIC
    ConfigurationService.h
    ConfigurationService.cpp
    SettingsDraft.h
)

# Public includes keep the "configuration/..." and "application/..." prefixes
# used by the rest of the application.
target_include_directories(keymist_configuration PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)

target_link_libraries(keymist_configuration
    PUBLIC
        keymist_application
        keymist_core
        keymist_compile_options
    PRIVATE
        Qt6::Core
)

set_target_properties(keymist_configuration PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
