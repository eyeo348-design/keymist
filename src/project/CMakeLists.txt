# Keymist project: Qt-independent project data model.
#
# The project document owns identity, metadata, settings, sequences, media
# assets, and bins. It depends on keymist_core for shared value types and on
# keymist_media for source identity and technical metadata. It never depends on
# Qt, the UI, decoding, rendering, or audio playback. Serialization is
# deliberately not part of this target.

add_library(keymist_project STATIC
    include/keymist/project/Clip.h
    include/keymist/project/Marker.h
    include/keymist/project/MediaAsset.h
    include/keymist/project/MediaBin.h
    include/keymist/project/MediaLibrary.h
    include/keymist/project/ProjectDocument.h
    include/keymist/project/ProjectMetadata.h
    include/keymist/project/ProjectSettings.h
    include/keymist/project/ProjectTypes.h
    include/keymist/project/ProjectValidation.h
    include/keymist/project/Sequence.h
    include/keymist/project/Track.h
    include/keymist/project/edit/EditOperations.h
    src/Clip.cpp
    src/Marker.cpp
    src/MediaAsset.cpp
    src/MediaBin.cpp
    src/MediaLibrary.cpp
    src/ProjectDocument.cpp
    src/ProjectError.h
    src/ProjectMetadata.cpp
    src/ProjectSettings.cpp
    src/ProjectTypes.cpp
    src/ProjectValidation.cpp
    src/Sequence.cpp
    src/Track.cpp
    src/edit/EditOperations.cpp
)

target_include_directories(keymist_project PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_project PUBLIC
    keymist_core
    keymist_media
    keymist_compile_options
)

set_target_properties(keymist_project PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
