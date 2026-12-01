# Keymist core: shared, Qt-independent foundations.
#
# The logging system is the first component. Future modules (media, project,
# timeline, audio, effects) may depend on core, but core must never depend on
# them or on Qt.

find_package(Threads REQUIRED)

add_library(keymist_core STATIC
    include/keymist/core/logging/LogConfig.h
    include/keymist/core/logging/LogLevel.h
    include/keymist/core/logging/LogRecord.h
    include/keymist/core/logging/Logger.h
    src/logging/LogConfig.cpp
    src/logging/LogFormatter.cpp
    src/logging/LogFormatter.h
    src/logging/Logger.cpp
)

# Public headers are included as "keymist/core/...".
target_include_directories(keymist_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_core PUBLIC
    keymist_compile_options
    Threads::Threads
)

# Core objects may be linked into shared libraries later, so keep them position
# independent on platforms that distinguish.
set_target_properties(keymist_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
