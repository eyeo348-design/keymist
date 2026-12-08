#include "keymist/media/MediaValidation.h"

#include <algorithm>
#include <string>
#include <utility>

namespace keymist::media
{

namespace
{

template <typename Id> std::string idText(const Id &id)
{
    return id.isValid() ? id.toString() : std::string("<invalid>");
}

void addIssue(MediaValidationReport &report, MediaValidationSeverity severity,
              MediaValidationCode code, std::string message,
              std::string objectId = {}, std::string context = {})
{
    report.add(MediaValidationIssue{severity, code, std::move(message),
                                    std::move(objectId), std::move(context)});
}

void validateAvailability(MediaAvailability availability,
                          const std::string &objectId,
                          MediaValidationReport &report)
{
    switch (availability)
    {
    case MediaAvailability::Missing:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MediaMissing,
                 "media source is marked missing; metadata is preserved",
                 objectId);
        break;
    case MediaAvailability::Offline:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MediaOffline,
                 "media source is offline; metadata is preserved", objectId);
        break;
    case MediaAvailability::Unreadable:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MediaUnreadable,
                 "media source is unreadable; metadata is preserved",
                 objectId);
        break;
    case MediaAvailability::Unsupported:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MediaUnsupported,
                 "media source uses an unsupported format; metadata is "
                 "preserved",
                 objectId);
        break;
    case MediaAvailability::Unknown:
    case MediaAvailability::Unverified:
    case MediaAvailability::Available:
        break;
    }
}

void validateMetadataStatus(MetadataStatus status, const std::string &objectId,
                            MediaValidationReport &report)
{
    switch (status)
    {
    case MetadataStatus::Unknown:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MetadataUnknown,
                 "technical metadata has not been established", objectId);
        break;
    case MetadataStatus::NotAnalyzed:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MetadataNotAnalyzed,
                 "media has not been analyzed; no values are assumed",
                 objectId);
        break;
    case MetadataStatus::Partial:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MetadataPartial,
                 "only part of the technical metadata was detected", objectId);
        break;
    case MetadataStatus::Failed:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MetadataDetectionFailed,
                 "metadata detection failed; existing metadata is preserved",
                 objectId);
        break;
    case MetadataStatus::Unavailable:
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::MetadataUnavailable,
                 "metadata is unavailable because the source cannot currently "
                 "be analyzed; existing metadata is preserved",
                 objectId);
        break;
    case MetadataStatus::Detected:
        break;
    }
}

void validateStream(const MediaStream &stream, const std::string &sourceId,
                    MediaValidationReport &report)
{
    const std::string streamContext =
        "source " + sourceId + ", stream " + std::to_string(stream.index);

    if (!isKnownStreamType(stream.type))
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidStream, "stream type is unknown",
                 sourceId, streamContext);
    }
    else if (stream.type == StreamType::Unknown)
    {
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::UnknownStreamType,
                 "stream type is not known to the model", sourceId,
                 streamContext);
    }

    if (!stream.isValid())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidStream,
                 "stream violates its invariants", sourceId, streamContext);
    }

    if (stream.video.has_value() && !stream.video->isValid())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidVideoMetadata,
                 "video stream metadata is invalid", sourceId, streamContext);
    }

    if (stream.audio.has_value() && !stream.audio->isValid())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidAudioMetadata,
                 "audio stream metadata is invalid", sourceId, streamContext);
    }

    if (stream.duration.has_value() && stream.duration->isNegative())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::NegativeDuration,
                 "stream duration must not be negative", sourceId,
                 streamContext);
    }
}

} // namespace

std::size_t
MediaValidationReport::count(MediaValidationSeverity severity) const noexcept
{
    std::size_t result = 0;

    for (const MediaValidationIssue &issue : issues_)
    {
        if (issue.severity == severity)
        {
            ++result;
        }
    }

    return result;
}

bool MediaValidationReport::contains(MediaValidationCode code) const noexcept
{
    return std::any_of(issues_.begin(), issues_.end(),
                       [code](const MediaValidationIssue &issue)
                       { return issue.code == code; });
}

MediaValidationReport validateMediaSource(const MediaSource &source)
{
    MediaValidationReport report;

    const std::string sourceId = idText(source.id());

    if (!source.id().isValid())
    {
        addIssue(report, MediaValidationSeverity::Fatal,
                 MediaValidationCode::InvalidSourceIdentity,
                 "media source identity must not be Nil");
    }

    if (!isValidMetadataText(source.originalFileName()))
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidSource,
                 "original filename is missing or invalid", sourceId);
    }

    if (!isKnownMediaSourceType(source.sourceType()))
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidSource,
                 "source type is unknown", sourceId);
    }

    if (!isKnownMediaCategory(source.category()))
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidSource,
                 "media category is unknown", sourceId);
    }
    else if (source.category() == MediaCategory::Unknown)
    {
        addIssue(report, MediaValidationSeverity::Warning,
                 MediaValidationCode::UnknownMediaCategory,
                 "media category has not been established", sourceId);
    }

    if (!source.location().isValid())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidLocation,
                 "source location is invalid", sourceId);
    }
    else
    {
        validateAvailability(source.location().availability(), sourceId,
                             report);
    }

    if (!source.fileIdentity().isValid())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidFileIdentity,
                 "file identity contains invalid text", sourceId);
    }

    if (source.format().has_value() && !source.format()->isValid())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidFormat,
                 "format metadata is invalid", sourceId);
    }

    if (source.duration().has_value() && source.duration()->isNegative())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::NegativeDuration,
                 "source duration must not be negative", sourceId);
    }

    if (!isKnownMetadataStatus(source.status()))
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidSource,
                 "metadata status is unknown", sourceId);
    }
    else
    {
        validateMetadataStatus(source.status(), sourceId, report);
    }

    if (source.image().has_value() && !source.image()->isValid())
    {
        addIssue(report, MediaValidationSeverity::Error,
                 MediaValidationCode::InvalidImageMetadata,
                 "image metadata is invalid", sourceId);
    }

    for (std::size_t index = 0; index < source.streams().size(); ++index)
    {
        const MediaStream &stream = source.streams()[index];
        validateStream(stream, sourceId, report);

        for (std::size_t other = index + 1; other < source.streams().size();
             ++other)
        {
            if (stream.index == source.streams()[other].index)
            {
                addIssue(report, MediaValidationSeverity::Fatal,
                         MediaValidationCode::DuplicateStreamIndex,
                         "two streams share the same source-local index",
                         sourceId,
                         "stream " + std::to_string(stream.index));
            }
        }
    }

    return report;
}

MediaValidationReport validateMediaCatalog(const MediaCatalog &catalog)
{
    MediaValidationReport report;

    for (std::size_t index = 0; index < catalog.sources().size(); ++index)
    {
        const MediaSource &source = catalog.sources()[index];
        const MediaValidationReport sourceReport = validateMediaSource(source);

        for (const MediaValidationIssue &issue : sourceReport.issues())
        {
            report.add(issue);
        }

        for (std::size_t other = index + 1; other < catalog.sources().size();
             ++other)
        {
            if (source.id() == catalog.sources()[other].id())
            {
                addIssue(report, MediaValidationSeverity::Fatal,
                         MediaValidationCode::DuplicateSourceId,
                         "duplicate media source identity", idText(source.id()),
                         "media catalog");
            }
        }
    }

    return report;
}

} // namespace keymist::media
