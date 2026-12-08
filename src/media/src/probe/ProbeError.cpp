#include "keymist/media/probe/ProbeError.h"

#include <utility>

namespace keymist::media::probe
{

core::errors::ErrorCode errorCodeFor(ProbeFailureKind kind) noexcept
{
    switch (kind)
    {
    case ProbeFailureKind::InvalidRequest:
        return core::errors::ErrorCode::InvalidArgument;
    case ProbeFailureKind::FileNotFound:
        return core::errors::ErrorCode::FileNotFound;
    case ProbeFailureKind::AccessDenied:
        return core::errors::ErrorCode::FileAccessDenied;
    case ProbeFailureKind::FileReadFailed:
        return core::errors::ErrorCode::FileReadFailed;
    case ProbeFailureKind::UnsupportedFormat:
        return core::errors::ErrorCode::UnsupportedMediaFormat;
    case ProbeFailureKind::CorruptMedia:
    case ProbeFailureKind::TruncatedMedia:
        return core::errors::ErrorCode::MediaProbeCorruptMedia;
    case ProbeFailureKind::NoStreams:
        return core::errors::ErrorCode::MediaProbeNoStreams;
    case ProbeFailureKind::BackendUnavailable:
        return core::errors::ErrorCode::MediaProbeBackendUnavailable;
    case ProbeFailureKind::BackendInitializationFailed:
    case ProbeFailureKind::BackendFailure:
    case ProbeFailureKind::BackendCrashed:
        return core::errors::ErrorCode::MediaProbeBackendFailure;
    case ProbeFailureKind::BackendTimeout:
        return core::errors::ErrorCode::MediaProbeTimeout;
    case ProbeFailureKind::Cancelled:
        return core::errors::ErrorCode::OperationCancelled;
    case ProbeFailureKind::InvalidOutput:
    case ProbeFailureKind::MalformedJson:
        return core::errors::ErrorCode::MediaProbeInvalidOutput;
    case ProbeFailureKind::MissingMetadata:
        return core::errors::ErrorCode::MediaProbeMissingMetadata;
    case ProbeFailureKind::ResourceExhausted:
        return core::errors::ErrorCode::MediaProbeResourceExhausted;
    case ProbeFailureKind::None:
    case ProbeFailureKind::InternalFailure:
        return core::errors::ErrorCode::InternalFailure;
    }

    return core::errors::ErrorCode::InternalFailure;
}

core::errors::Error makeProbeError(ProbeFailureKind kind, std::string message,
                                   std::string detail)
{
    core::errors::Error error =
        core::errors::makeError(errorCodeFor(kind), std::move(message));

    if (!detail.empty())
    {
        error = error.withDetail(std::move(detail));
    }

    return error.withModule("media");
}

ProbeFailure makeProbeFailure(ProbeFailureKind kind, std::filesystem::path path,
                              std::string message, std::string detail,
                              std::optional<std::uint32_t> streamIndex)
{
    ProbeFailure failure;
    failure.kind = kind;
    failure.error = makeProbeError(kind, std::move(message), std::move(detail));
    failure.path = std::move(path);
    failure.streamIndex = streamIndex;
    return failure;
}

std::optional<MediaAvailability>
mediaAvailabilityFor(ProbeFailureKind kind) noexcept
{
    switch (kind)
    {
    case ProbeFailureKind::FileNotFound:
        return MediaAvailability::Missing;
    case ProbeFailureKind::AccessDenied:
    case ProbeFailureKind::FileReadFailed:
    case ProbeFailureKind::CorruptMedia:
    case ProbeFailureKind::TruncatedMedia:
        return MediaAvailability::Unreadable;
    case ProbeFailureKind::UnsupportedFormat:
        return MediaAvailability::Unsupported;
    case ProbeFailureKind::None:
    case ProbeFailureKind::InvalidRequest:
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
        return std::nullopt;
    }

    return std::nullopt;
}

} // namespace keymist::media::probe
