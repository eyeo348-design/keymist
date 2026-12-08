# Keymist media: Qt-independent media source and technical metadata model.
#
# The media model describes imported sources, their streams, formats, and
# technical properties. It does not probe, decode, play, render, or import
# media, and it must never depend on the project, timeline, UI, or Qt.
#
# keymist_media depends on keymist_core only. The project layer may depend on
# this library to reference sources, but this library never includes a project
# header.

add_library(keymist_media STATIC
    include/keymist/media/AudioStreamMetadata.h
    include/keymist/media/ColorMetadata.h
    include/keymist/media/ImageMetadata.h
    include/keymist/media/MediaCatalog.h
    include/keymist/media/MediaFormat.h
    include/keymist/media/MediaLocation.h
    include/keymist/media/MediaSource.h
    include/keymist/media/MediaStream.h
    include/keymist/media/MediaTypes.h
    include/keymist/media/MediaValidation.h
    include/keymist/media/VideoStreamMetadata.h
    src/AudioStreamMetadata.cpp
    src/ImageMetadata.cpp
    src/MediaCatalog.cpp
    src/MediaError.h
    src/MediaFormat.cpp
    src/MediaLocation.cpp
    src/MediaSource.cpp
    src/MediaStream.cpp
    src/MediaTypes.cpp
    src/MediaValidation.cpp
    src/VideoStreamMetadata.cpp
)

target_include_directories(keymist_media PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_media PUBLIC
    keymist_core
    keymist_compile_options
)

set_target_properties(keymist_media PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
