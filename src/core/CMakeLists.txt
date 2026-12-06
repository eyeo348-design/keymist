# Keymist core: shared, Qt-independent foundations.
#
# Logging, error handling, value types, the timebase system, and UUID generation
# are the shared components. Future modules (media, project, timeline, audio,
# effects) may depend on core, but core must never depend on them or on Qt.
#
# Threads::Threads is discovered centrally in cmake/Dependencies.cmake.

add_library(keymist_core STATIC
    include/keymist/core/errors/Error.h
    include/keymist/core/errors/ErrorCategory.h
    include/keymist/core/errors/ErrorCode.h
    include/keymist/core/errors/ErrorHandler.h
    include/keymist/core/errors/Result.h
    include/keymist/core/logging/LogConfig.h
    include/keymist/core/logging/LogLevel.h
    include/keymist/core/logging/LogRecord.h
    include/keymist/core/logging/Logger.h
    include/keymist/core/time/FrameRate.h
    include/keymist/core/time/SampleRate.h
    include/keymist/core/time/TimeConversion.h
    include/keymist/core/time/TimeSystem.h
    include/keymist/core/time/Timebase.h
    include/keymist/core/types/ByteSize.h
    include/keymist/core/types/Color.h
    include/keymist/core/types/Geometry.h
    include/keymist/core/types/Ids.h
    include/keymist/core/types/Rational.h
    include/keymist/core/types/TimeRange.h
    include/keymist/core/types/TimeValue.h
    include/keymist/core/types/Version.h
    include/keymist/core/types/Types.h
    include/keymist/core/uuid/Uuid.h
    include/keymist/core/uuid/UuidGenerator.h
    include/keymist/core/video/AspectRatio.h
    include/keymist/core/video/ScanMode.h
    include/keymist/core/video/SequenceConfig.h
    include/keymist/core/video/VideoCapabilities.h
    include/keymist/core/video/VideoFormat.h
    include/keymist/core/video/VideoPreset.h
    include/keymist/core/video/VideoResolution.h
    include/keymist/core/video/VideoStandards.h
    include/keymist/core/video/VideoSystem.h
    src/errors/Error.cpp
    src/errors/ErrorHandler.cpp
    src/logging/LogConfig.cpp
    src/logging/LogFormatter.cpp
    src/logging/LogFormatter.h
    src/logging/Logger.cpp
    src/time/FrameRate.cpp
    src/time/SampleRate.cpp
    src/time/TimeConversion.cpp
    src/time/Timebase.cpp
    src/types/Ids.cpp
    src/types/Rational.cpp
    src/types/TimeRange.cpp
    src/types/TimeValue.cpp
    src/types/Version.cpp
    src/uuid/SecureRandom.h
    src/uuid/Uuid.cpp
    src/uuid/UuidGenerator.cpp
    src/video/AspectRatio.cpp
    src/video/ScanMode.cpp
    src/video/SequenceConfig.cpp
    src/video/VideoCapabilities.cpp
    src/video/VideoError.h
    src/video/VideoFormat.cpp
    src/video/VideoPreset.cpp
    src/video/VideoResolution.cpp
    src/video/VideoStandards.cpp
)

if(WIN32)
    target_sources(keymist_core PRIVATE src/uuid/SecureRandomWindows.cpp)
else()
    target_sources(keymist_core PRIVATE src/uuid/SecureRandomPosix.cpp)
endif()

# Public headers are included as "keymist/core/...".
target_include_directories(keymist_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(keymist_core PUBLIC
    keymist_compile_options
    Threads::Threads
)

# BCryptGenRandom is the Windows system-preferred CSPRNG. The dependency is
# private to the implementation; no platform header appears in public Core
# headers.
if(WIN32)
    target_link_libraries(keymist_core PRIVATE bcrypt)
endif()

# Core objects may be linked into shared libraries later, so keep them position
# independent on platforms that distinguish.
set_target_properties(keymist_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
