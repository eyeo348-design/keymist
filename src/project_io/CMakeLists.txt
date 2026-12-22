# Keymist project I/O: project-file serialization and filesystem access.
#
# This target owns the on-disk project schema, the strict JSON reader/writer, and
# the in-memory and file-based save/load entry points. The domain model in
# keymist_project stays independent of serialization.
#
# It is Qt-independent and uses only the C++20 standard library plus the shared
# Keymist modules. It never probes, decodes, or opens source media.

add_library(keymist_project_io STATIC
    include/keymist/project_io/ProjectFile.h
    src/JsonValue.cpp
    src/JsonValue.h
    src/ProjectFile.cpp
    src/ProjectIoError.h
    src/ProjectReader.cpp
    src/ProjectSchema.cpp
    src/ProjectSchema.h
    src/ProjectWriter.cpp
)

target_include_directories(keymist_project_io PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_project_io PUBLIC
    keymist_core
    keymist_media
    keymist_project
    keymist_compile_options
)

set_target_properties(keymist_project_io PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
