#pragma once

#include "keymist/media/MediaCatalog.h"
#include "keymist/media/MediaSource.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keymist::media
{

enum class MediaValidationSeverity : int
{
    // The source or catalog is structurally broken: a nil identity, duplicate
    // source or stream identity. The object graph cannot be trusted.
    Fatal = 0,

    // A metadata value violates its own invariant.
    Error = 1,

    // Recoverable information: missing media, unsupported media, unknown or
    // partial metadata, or a stream type the model does not interpret.
    Warning = 2,
};

constexpr std::string_view
toString(MediaValidationSeverity severity) noexcept
{
    switch (severity)
    {
    case MediaValidationSeverity::Fatal:
        return "Fatal";
    case MediaValidationSeverity::Error:
        return "Error";
    case MediaValidationSeverity::Warning:
        return "Warning";
    }

    return "UnknownMediaValidationSeverity";
}

enum class MediaValidationCode : int
{
    InvalidSourceIdentity = 0,
    InvalidSource,
    DuplicateSourceId,
    InvalidLocation,
    InvalidFormat,
    InvalidFileIdentity,
    InvalidStream,
    DuplicateStreamIndex,
    InvalidVideoMetadata,
    InvalidAudioMetadata,
    InvalidImageMetadata,
    UnknownStreamType,
    UnknownMediaCategory,
    NegativeDuration,
    MetadataUnknown,
    MetadataNotAnalyzed,
    MetadataPartial,
    MetadataDetectionFailed,
    MetadataUnavailable,
    MediaMissing,
    MediaOffline,
    MediaUnreadable,
    MediaUnsupported,
};

constexpr std::string_view toString(MediaValidationCode code) noexcept
{
    switch (code)
    {
    case MediaValidationCode::InvalidSourceIdentity:
        return "InvalidSourceIdentity";
    case MediaValidationCode::InvalidSource:
        return "InvalidSource";
    case MediaValidationCode::DuplicateSourceId:
        return "DuplicateSourceId";
    case MediaValidationCode::InvalidLocation:
        return "InvalidLocation";
    case MediaValidationCode::InvalidFormat:
        return "InvalidFormat";
    case MediaValidationCode::InvalidFileIdentity:
        return "InvalidFileIdentity";
    case MediaValidationCode::InvalidStream:
        return "InvalidStream";
    case MediaValidationCode::DuplicateStreamIndex:
        return "DuplicateStreamIndex";
    case MediaValidationCode::InvalidVideoMetadata:
        return "InvalidVideoMetadata";
    case MediaValidationCode::InvalidAudioMetadata:
        return "InvalidAudioMetadata";
    case MediaValidationCode::InvalidImageMetadata:
        return "InvalidImageMetadata";
    case MediaValidationCode::UnknownStreamType:
        return "UnknownStreamType";
    case MediaValidationCode::UnknownMediaCategory:
        return "UnknownMediaCategory";
    case MediaValidationCode::NegativeDuration:
        return "NegativeDuration";
    case MediaValidationCode::MetadataUnknown:
        return "MetadataUnknown";
    case MediaValidationCode::MetadataNotAnalyzed:
        return "MetadataNotAnalyzed";
    case MediaValidationCode::MetadataPartial:
        return "MetadataPartial";
    case MediaValidationCode::MetadataDetectionFailed:
        return "MetadataDetectionFailed";
    case MediaValidationCode::MetadataUnavailable:
        return "MetadataUnavailable";
    case MediaValidationCode::MediaMissing:
        return "MediaMissing";
    case MediaValidationCode::MediaOffline:
        return "MediaOffline";
    case MediaValidationCode::MediaUnreadable:
        return "MediaUnreadable";
    case MediaValidationCode::MediaUnsupported:
        return "MediaUnsupported";
    }

    return "UnknownMediaValidationCode";
}

struct MediaValidationIssue
{
    MediaValidationSeverity severity = MediaValidationSeverity::Warning;
    MediaValidationCode code = MediaValidationCode::InvalidSource;
    std::string message;
    std::string objectId;
    std::string context;

    friend bool operator==(const MediaValidationIssue &lhs,
                           const MediaValidationIssue &rhs) = default;
};

// A deterministic, read-only validation result. Validation never mutates or
// repairs a source or catalog.
class MediaValidationReport final
{
public:
    MediaValidationReport() = default;

    void add(MediaValidationIssue issue)
    {
        issues_.push_back(std::move(issue));
    }

    [[nodiscard]] const std::vector<MediaValidationIssue> &issues() const noexcept
    {
        return issues_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return issues_.empty();
    }

    [[nodiscard]] std::size_t
    count(MediaValidationSeverity severity) const noexcept;

    [[nodiscard]] bool hasFatalErrors() const noexcept
    {
        return count(MediaValidationSeverity::Fatal) > 0;
    }

    [[nodiscard]] bool hasErrors() const noexcept
    {
        return hasFatalErrors() ||
               count(MediaValidationSeverity::Error) > 0;
    }

    [[nodiscard]] bool hasWarnings() const noexcept
    {
        return count(MediaValidationSeverity::Warning) > 0;
    }

    [[nodiscard]] bool isValid() const noexcept
    {
        return !hasErrors();
    }

    [[nodiscard]] bool contains(MediaValidationCode code) const noexcept;

private:
    std::vector<MediaValidationIssue> issues_;
};

// Pure checks of technical media metadata. Missing optional metadata is not an
// error; it is reported as a warning through the metadata status.
[[nodiscard]] MediaValidationReport
validateMediaSource(const MediaSource &source);

[[nodiscard]] MediaValidationReport
validateMediaCatalog(const MediaCatalog &catalog);

} // namespace keymist::media
