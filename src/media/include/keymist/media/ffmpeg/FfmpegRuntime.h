#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace keymist::media::ffmpeg
{

// How FFmpeg support is present in this Keymist build and process.
enum class Availability : int
{
    // Keymist was configured with KEYMIST_ENABLE_FFMPEG=OFF.
    Disabled = 0,

    // FFmpeg libraries are linked and the runtime versions are compatible with
    // the headers Keymist was compiled against.
    Available = 1,

    // FFmpeg was enabled at configure time, but the process cannot use the
    // linked libraries safely (for example a runtime/header major mismatch).
    Unavailable = 2,
};

constexpr bool isKnownAvailability(Availability value) noexcept
{
    switch (value)
    {
    case Availability::Disabled:
    case Availability::Available:
    case Availability::Unavailable:
        return true;
    }
    return false;
}

constexpr std::string_view toString(Availability value) noexcept
{
    switch (value)
    {
    case Availability::Disabled:
        return "Disabled";
    case Availability::Available:
        return "Available";
    case Availability::Unavailable:
        return "Unavailable";
    }
    return "UnknownAvailability";
}

// Version information for one linked FFmpeg library. All values are plain
// Keymist-owned data; no FFmpeg header or type is exposed to callers.
struct LibraryInfo
{
    std::string name;
    std::string version;
    unsigned compileTimeMajor = 0;
    unsigned compileTimeMinor = 0;
    unsigned compileTimeMicro = 0;
    unsigned runtimeMajor = 0;
    unsigned runtimeMinor = 0;
    unsigned runtimeMicro = 0;

    friend bool operator==(const LibraryInfo &lhs,
                           const LibraryInfo &rhs) = default;
};

// A snapshot of what FFmpeg support this build provides. The information is
// read-only and safe to call from any thread. No deprecated FFmpeg global
// initialization APIs are used.
struct RuntimeInfo
{
    bool compiledIn = false;
    bool available = false;
    Availability availability = Availability::Disabled;

    // True once the one-time logging bridge has been installed.
    bool loggingInitialized = false;

    // Runtime library identification, for example "9.1-full_build-www.gyan.dev".
    std::string version;
    std::string license;
    std::string configuration;

    // Human-readable explanation when availability is not Available.
    std::string status;

    std::vector<LibraryInfo> libraries;
};

// Returns the current runtime/build information. Calling this function may
// install the one-time non-flooding FFmpeg log bridge on the first call in an
// FFmpeg-enabled build.
[[nodiscard]] RuntimeInfo runtimeInfo();

// Ensures the one-time runtime/logging setup has run. Returns true when the
// linked FFmpeg runtime is usable. Safe to call repeatedly from any thread.
[[nodiscard]] bool ensureRuntimeInitialized() noexcept;

// Keymist-owned classification for an FFmpeg error code (a negative AVERROR
// value). The raw numeric code is accepted so callers do not need FFmpeg
// headers; the mapping itself is implemented only in FFmpeg-enabled builds.
enum class ErrorCategory : int
{
    None = 0,
    InvalidMedia,
    UnsupportedFormat,
    UnsupportedCodec,
    MissingFfmpeg,
    FileAccess,
    CorruptMedia,
    ResourceExhausted,
    Cancelled,
    Timeout,
    EndOfFile,
    Internal,
    Unknown,
};

constexpr bool isKnownErrorCategory(ErrorCategory category) noexcept
{
    switch (category)
    {
    case ErrorCategory::None:
    case ErrorCategory::InvalidMedia:
    case ErrorCategory::UnsupportedFormat:
    case ErrorCategory::UnsupportedCodec:
    case ErrorCategory::MissingFfmpeg:
    case ErrorCategory::FileAccess:
    case ErrorCategory::CorruptMedia:
    case ErrorCategory::ResourceExhausted:
    case ErrorCategory::Cancelled:
    case ErrorCategory::Timeout:
    case ErrorCategory::EndOfFile:
    case ErrorCategory::Internal:
    case ErrorCategory::Unknown:
        return true;
    }
    return false;
}

constexpr std::string_view toString(ErrorCategory category) noexcept
{
    switch (category)
    {
    case ErrorCategory::None:
        return "None";
    case ErrorCategory::InvalidMedia:
        return "InvalidMedia";
    case ErrorCategory::UnsupportedFormat:
        return "UnsupportedFormat";
    case ErrorCategory::UnsupportedCodec:
        return "UnsupportedCodec";
    case ErrorCategory::MissingFfmpeg:
        return "MissingFfmpeg";
    case ErrorCategory::FileAccess:
        return "FileAccess";
    case ErrorCategory::CorruptMedia:
        return "CorruptMedia";
    case ErrorCategory::ResourceExhausted:
        return "ResourceExhausted";
    case ErrorCategory::Cancelled:
        return "Cancelled";
    case ErrorCategory::Timeout:
        return "Timeout";
    case ErrorCategory::EndOfFile:
        return "EndOfFile";
    case ErrorCategory::Internal:
        return "Internal";
    case ErrorCategory::Unknown:
        return "Unknown";
    }
    return "UnknownErrorCategory";
}

[[nodiscard]] ErrorCategory classifyError(int ffmpegErrorCode) noexcept;

// Formats an FFmpeg error code through av_strerror() in FFmpeg-enabled builds.
// In disabled builds it returns a plain Keymist description.
[[nodiscard]] std::string describeError(int ffmpegErrorCode);

} // namespace keymist::media::ffmpeg
