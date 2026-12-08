#pragma once

#include <string_view>

namespace keymist::core::errors
{

// Stable, application-level error identity.
//
// The numeric values are part of the public contract: never renumber an
// existing code, and add new codes inside the reserved block for their module.
// Codes are deliberately independent of operating-system or third-party error
// numbers. Platform details belong in Error::detail(), not in the code, so
// programmatic checks stay portable.
//
// Blocks:
//   0-99    General and core codes
//   100-199 File system
//   200-299 Project
//   300-399 Media
//   (Audio, timeline, and effects will receive their own blocks when those
//    modules exist.)
enum class ErrorCode : int
{
    GeneralUnknown = 0,
    InvalidArgument = 1,
    OperationCancelled = 2,
    ResourceUnavailable = 3,

    // A broken invariant or a programming error rather than a normal
    // operational failure.
    InternalFailure = 10,

    FileNotFound = 100,
    FileAccessDenied = 101,
    FileReadFailed = 102,
    FileWriteFailed = 103,

    InvalidProject = 200,

    UnsupportedMediaFormat = 300,
    InvalidMediaSource = 301,
    InvalidMediaMetadata = 302,
    UnknownMediaSource = 303,
    DuplicateMediaSource = 304,
};

// Stable, human-readable name used in logs and diagnostics. It is not a
// user-facing, localized string.
constexpr std::string_view toString(ErrorCode code) noexcept
{
    switch (code)
    {
    case ErrorCode::GeneralUnknown:
        return "GeneralUnknown";
    case ErrorCode::InvalidArgument:
        return "InvalidArgument";
    case ErrorCode::OperationCancelled:
        return "OperationCancelled";
    case ErrorCode::ResourceUnavailable:
        return "ResourceUnavailable";
    case ErrorCode::InternalFailure:
        return "InternalFailure";
    case ErrorCode::FileNotFound:
        return "FileNotFound";
    case ErrorCode::FileAccessDenied:
        return "FileAccessDenied";
    case ErrorCode::FileReadFailed:
        return "FileReadFailed";
    case ErrorCode::FileWriteFailed:
        return "FileWriteFailed";
    case ErrorCode::InvalidProject:
        return "InvalidProject";
    case ErrorCode::UnsupportedMediaFormat:
        return "UnsupportedMediaFormat";
    case ErrorCode::InvalidMediaSource:
        return "InvalidMediaSource";
    case ErrorCode::InvalidMediaMetadata:
        return "InvalidMediaMetadata";
    case ErrorCode::UnknownMediaSource:
        return "UnknownMediaSource";
    case ErrorCode::DuplicateMediaSource:
        return "DuplicateMediaSource";
    }

    return "UnknownErrorCode";
}

// True for the codes defined above. Useful when validating values that came
// from external input or serialized data.
constexpr bool isKnownErrorCode(ErrorCode code) noexcept
{
    switch (code)
    {
    case ErrorCode::GeneralUnknown:
    case ErrorCode::InvalidArgument:
    case ErrorCode::OperationCancelled:
    case ErrorCode::ResourceUnavailable:
    case ErrorCode::InternalFailure:
    case ErrorCode::FileNotFound:
    case ErrorCode::FileAccessDenied:
    case ErrorCode::FileReadFailed:
    case ErrorCode::FileWriteFailed:
    case ErrorCode::InvalidProject:
    case ErrorCode::UnsupportedMediaFormat:
    case ErrorCode::InvalidMediaSource:
    case ErrorCode::InvalidMediaMetadata:
    case ErrorCode::UnknownMediaSource:
    case ErrorCode::DuplicateMediaSource:
        return true;
    }

    return false;
}

} // namespace keymist::core::errors
