#pragma once

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/media/MediaTypes.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace keymist::media::probe
{

// The specific way a probe failed. These values are deliberately finer grained
// than core::errors::ErrorCode because callers need to distinguish, for
// example, a missing executable from a backend that produced malformed JSON or
// from a file that contains no streams. Every kind maps to a stable shared
// ErrorCode so failures still integrate with the application error system.
enum class ProbeFailureKind : int
{
    None = 0,

    InvalidRequest,
    FileNotFound,
    AccessDenied,
    FileReadFailed,
    UnsupportedFormat,
    CorruptMedia,
    TruncatedMedia,
    NoStreams,

    BackendUnavailable,
    BackendInitializationFailed,
    BackendFailure,
    BackendTimeout,
    Cancelled,
    InvalidOutput,
    MalformedJson,
    MissingMetadata,
    BackendCrashed,

    ResourceExhausted,
    InternalFailure,
};

constexpr bool isKnownProbeFailureKind(ProbeFailureKind kind) noexcept
{
    switch (kind)
    {
    case ProbeFailureKind::None:
    case ProbeFailureKind::InvalidRequest:
    case ProbeFailureKind::FileNotFound:
    case ProbeFailureKind::AccessDenied:
    case ProbeFailureKind::FileReadFailed:
    case ProbeFailureKind::UnsupportedFormat:
    case ProbeFailureKind::CorruptMedia:
    case ProbeFailureKind::TruncatedMedia:
    case ProbeFailureKind::NoStreams:
    case ProbeFailureKind::BackendUnavailable:
    case ProbeFailureKind::BackendInitializationFailed:
    case ProbeFailureKind::BackendFailure:
    case ProbeFailureKind::BackendTimeout:
    case ProbeFailureKind::Cancelled:
    case ProbeFailureKind::InvalidOutput:
    case ProbeFailureKind::MalformedJson:
    case ProbeFailureKind::MissingMetadata:
    case ProbeFailureKind::BackendCrashed:
    case ProbeFailureKind::ResourceExhausted:
    case ProbeFailureKind::InternalFailure:
        return true;
    }

    return false;
}

constexpr std::string_view toString(ProbeFailureKind kind) noexcept
{
    switch (kind)
    {
    case ProbeFailureKind::None:
        return "None";
    case ProbeFailureKind::InvalidRequest:
        return "InvalidRequest";
    case ProbeFailureKind::FileNotFound:
        return "FileNotFound";
    case ProbeFailureKind::AccessDenied:
        return "AccessDenied";
    case ProbeFailureKind::FileReadFailed:
        return "FileReadFailed";
    case ProbeFailureKind::UnsupportedFormat:
        return "UnsupportedFormat";
    case ProbeFailureKind::CorruptMedia:
        return "CorruptMedia";
    case ProbeFailureKind::TruncatedMedia:
        return "TruncatedMedia";
    case ProbeFailureKind::NoStreams:
        return "NoStreams";
    case ProbeFailureKind::BackendUnavailable:
        return "BackendUnavailable";
    case ProbeFailureKind::BackendInitializationFailed:
        return "BackendInitializationFailed";
    case ProbeFailureKind::BackendFailure:
        return "BackendFailure";
    case ProbeFailureKind::BackendTimeout:
        return "BackendTimeout";
    case ProbeFailureKind::Cancelled:
        return "Cancelled";
    case ProbeFailureKind::InvalidOutput:
        return "InvalidOutput";
    case ProbeFailureKind::MalformedJson:
        return "MalformedJson";
    case ProbeFailureKind::MissingMetadata:
        return "MissingMetadata";
    case ProbeFailureKind::BackendCrashed:
        return "BackendCrashed";
    case ProbeFailureKind::ResourceExhausted:
        return "ResourceExhausted";
    case ProbeFailureKind::InternalFailure:
        return "InternalFailure";
    }

    return "UnknownProbeFailureKind";
}

// A non-fatal normalization observation. Warnings travel with a successful
// result so a caller can explain why the metadata is Partial and which value
// was ignored or rounded. A warning never replaces a value with a guessed one.
enum class ProbeWarningCode : int
{
    MissingField = 0,
    InvalidField,
    UnsupportedValue,
    UnknownStreamType,
    InexactTime,
    DurationFromStream,
    MissingStreamIndex,
    DuplicateStreamIndex,
    MetadataIncomplete,
};

constexpr bool isKnownProbeWarningCode(ProbeWarningCode code) noexcept
{
    switch (code)
    {
    case ProbeWarningCode::MissingField:
    case ProbeWarningCode::InvalidField:
    case ProbeWarningCode::UnsupportedValue:
    case ProbeWarningCode::UnknownStreamType:
    case ProbeWarningCode::InexactTime:
    case ProbeWarningCode::DurationFromStream:
    case ProbeWarningCode::MissingStreamIndex:
    case ProbeWarningCode::DuplicateStreamIndex:
    case ProbeWarningCode::MetadataIncomplete:
        return true;
    }

    return false;
}

constexpr std::string_view toString(ProbeWarningCode code) noexcept
{
    switch (code)
    {
    case ProbeWarningCode::MissingField:
        return "MissingField";
    case ProbeWarningCode::InvalidField:
        return "InvalidField";
    case ProbeWarningCode::UnsupportedValue:
        return "UnsupportedValue";
    case ProbeWarningCode::UnknownStreamType:
        return "UnknownStreamType";
    case ProbeWarningCode::InexactTime:
        return "InexactTime";
    case ProbeWarningCode::DurationFromStream:
        return "DurationFromStream";
    case ProbeWarningCode::MissingStreamIndex:
        return "MissingStreamIndex";
    case ProbeWarningCode::DuplicateStreamIndex:
        return "DuplicateStreamIndex";
    case ProbeWarningCode::MetadataIncomplete:
        return "MetadataIncomplete";
    }

    return "UnknownProbeWarningCode";
}

struct ProbeWarning
{
    ProbeWarningCode code = ProbeWarningCode::MetadataIncomplete;
    std::string message;
    std::optional<std::uint32_t> streamIndex;

    friend bool operator==(const ProbeWarning &lhs,
                           const ProbeWarning &rhs) = default;
};

// A structured probe failure. `error` uses the shared error system and always
// carries module "media". The kind remains available programmatically, and the
// path identifies the requested source without adding it to every message.
struct ProbeFailure
{
    ProbeFailureKind kind = ProbeFailureKind::InternalFailure;
    std::optional<core::errors::Error> error;
    std::filesystem::path path;
    std::optional<std::uint32_t> streamIndex;

    [[nodiscard]] bool isValid() const noexcept
    {
        return isKnownProbeFailureKind(kind) &&
               kind != ProbeFailureKind::None && error.has_value();
    }
};

// Maps a structured probe failure to the shared error code used inside
// core::errors::Error. The mapping is stable and intentionally lossy: the
// ProbeFailureKind retains the precise cause.
[[nodiscard]] core::errors::ErrorCode
errorCodeFor(ProbeFailureKind kind) noexcept;

// Builds a shared error for a probe failure. The message and detail are
// technical text; callers must not treat backend output as instructions.
[[nodiscard]] core::errors::Error
makeProbeError(ProbeFailureKind kind, std::string message,
               std::string detail = {});

[[nodiscard]] ProbeFailure
makeProbeFailure(ProbeFailureKind kind, std::filesystem::path path,
                 std::string message, std::string detail = {},
                 std::optional<std::uint32_t> streamIndex = std::nullopt);

// The availability state a caller should apply to a source when probing fails,
// or std::nullopt when the failure does not establish availability. A probe
// never changes a MediaCatalog by itself.
[[nodiscard]] std::optional<MediaAvailability>
mediaAvailabilityFor(ProbeFailureKind kind) noexcept;

} // namespace keymist::media::probe
