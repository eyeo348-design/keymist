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
//   400-499 Commands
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
    ProjectFileInvalid = 201,
    ProjectFileUnsupportedVersion = 202,
    ProjectFileTooLarge = 203,
    ProjectFileResourceLimit = 204,

    UnsupportedMediaFormat = 300,
    InvalidMediaSource = 301,
    InvalidMediaMetadata = 302,
    UnknownMediaSource = 303,
    DuplicateMediaSource = 304,

    // Media probing. These codes describe operational probe failures. The
    // structured ProbeFailureKind in keymist_media retains the more specific
    // distinction (for example malformed backend output versus missing
    // metadata) while still integrating with the shared error system.
    MediaProbeBackendUnavailable = 305,
    MediaProbeBackendFailure = 306,
    MediaProbeTimeout = 307,
    MediaProbeInvalidOutput = 308,
    MediaProbeMissingMetadata = 309,
    MediaProbeResourceExhausted = 310,
    MediaProbeCorruptMedia = 311,
    MediaProbeNoStreams = 312,

    // Command registry and execution.
    CommandNotFound = 400,
    CommandAlreadyRegistered = 401,
    CommandInvalidContext = 402,
    CommandUnavailable = 403,
    CommandShortcutConflict = 404,
    CommandRegistryClosed = 405,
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
    case ErrorCode::ProjectFileInvalid:
        return "ProjectFileInvalid";
    case ErrorCode::ProjectFileUnsupportedVersion:
        return "ProjectFileUnsupportedVersion";
    case ErrorCode::ProjectFileTooLarge:
        return "ProjectFileTooLarge";
    case ErrorCode::ProjectFileResourceLimit:
        return "ProjectFileResourceLimit";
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
    case ErrorCode::MediaProbeBackendUnavailable:
        return "MediaProbeBackendUnavailable";
    case ErrorCode::MediaProbeBackendFailure:
        return "MediaProbeBackendFailure";
    case ErrorCode::MediaProbeTimeout:
        return "MediaProbeTimeout";
    case ErrorCode::MediaProbeInvalidOutput:
        return "MediaProbeInvalidOutput";
    case ErrorCode::MediaProbeMissingMetadata:
        return "MediaProbeMissingMetadata";
    case ErrorCode::MediaProbeResourceExhausted:
        return "MediaProbeResourceExhausted";
    case ErrorCode::MediaProbeCorruptMedia:
        return "MediaProbeCorruptMedia";
    case ErrorCode::MediaProbeNoStreams:
        return "MediaProbeNoStreams";
    case ErrorCode::CommandNotFound:
        return "CommandNotFound";
    case ErrorCode::CommandAlreadyRegistered:
        return "CommandAlreadyRegistered";
    case ErrorCode::CommandInvalidContext:
        return "CommandInvalidContext";
    case ErrorCode::CommandUnavailable:
        return "CommandUnavailable";
    case ErrorCode::CommandShortcutConflict:
        return "CommandShortcutConflict";
    case ErrorCode::CommandRegistryClosed:
        return "CommandRegistryClosed";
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
    case ErrorCode::ProjectFileInvalid:
    case ErrorCode::ProjectFileUnsupportedVersion:
    case ErrorCode::ProjectFileTooLarge:
    case ErrorCode::ProjectFileResourceLimit:
    case ErrorCode::UnsupportedMediaFormat:
    case ErrorCode::InvalidMediaSource:
    case ErrorCode::InvalidMediaMetadata:
    case ErrorCode::UnknownMediaSource:
    case ErrorCode::DuplicateMediaSource:
    case ErrorCode::MediaProbeBackendUnavailable:
    case ErrorCode::MediaProbeBackendFailure:
    case ErrorCode::MediaProbeTimeout:
    case ErrorCode::MediaProbeInvalidOutput:
    case ErrorCode::MediaProbeMissingMetadata:
    case ErrorCode::MediaProbeResourceExhausted:
    case ErrorCode::MediaProbeCorruptMedia:
    case ErrorCode::MediaProbeNoStreams:
    case ErrorCode::CommandNotFound:
    case ErrorCode::CommandAlreadyRegistered:
    case ErrorCode::CommandInvalidContext:
    case ErrorCode::CommandUnavailable:
    case ErrorCode::CommandShortcutConflict:
    case ErrorCode::CommandRegistryClosed:
        return true;
    }

    return false;
}

} // namespace keymist::core::errors
