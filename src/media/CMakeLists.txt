# Keymist media: Qt-independent media source and technical metadata model, plus
# the probing service that populates it.
#
# The media model describes imported sources, their streams, formats, and
# technical properties. Probing reads container and stream headers through an
# optional external tool; it does not decode, play, render, or import media. This
# library must never depend on the project, timeline, UI, or Qt.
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
    include/keymist/media/probe/FfprobeBackend.h
    include/keymist/media/probe/ProbeBackend.h
    include/keymist/media/probe/ProbeCache.h
    include/keymist/media/probe/ProbeCancellation.h
    include/keymist/media/probe/ProbeError.h
    include/keymist/media/probe/ProbeJson.h
    include/keymist/media/probe/ProbeNormalizer.h
    include/keymist/media/probe/ProbeOptions.h
    include/keymist/media/probe/ProbeService.h
    include/keymist/media/probe/ProbedMedia.h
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
    src/probe/FfprobeBackend.cpp
    src/probe/ProbeCache.cpp
    src/probe/ProbeError.cpp
    src/probe/ProbeJson.cpp
    src/probe/ProbeNormalizer.cpp
    src/probe/ProbeService.cpp
    src/probe/ProbedMedia.cpp
    src/probe/ProcessRunner.cpp
    src/probe/ProcessRunner.h
    src/probe/ProbeSupport.h
)

target_include_directories(keymist_media PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_media PUBLIC
    keymist_core
    keymist_compile_options
    Threads::Threads
)

set_target_properties(keymist_media PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
