#include "keymist/media/MediaSource.h"

#include "MediaError.h"

#include <utility>

namespace keymist::media
{

namespace
{

core::errors::Error sourceError(std::string message, std::string detail)
{
    return detail::mediaError(core::errors::ErrorCode::InvalidMediaSource,
                              std::move(message), std::move(detail));
}

core::errors::Error metadataError(std::string message, std::string detail)
{
    return detail::mediaError(core::errors::ErrorCode::InvalidMediaMetadata,
                              std::move(message), std::move(detail));
}

bool isValidName(const std::string &name) noexcept
{
    return isValidMetadataText(name);
}

} // namespace

MediaSource::MediaSource(core::types::MediaSourceId id, MediaSourceInfo info)
    : id_(id), originalFileName_(std::move(info.originalFileName)),
      sourceType_(info.sourceType), category_(info.category),
      location_(std::move(info.location)),
      fileIdentity_(std::move(info.fileIdentity)),
      format_(std::move(info.format)), duration_(info.duration),
      status_(info.status), image_(std::move(info.image)),
      streams_(std::move(info.streams))
{
}

core::errors::Result<MediaSource>
MediaSource::create(core::types::MediaSourceId id, MediaSourceInfo info)
{
    if (!id.isValid())
    {
        return core::errors::Result<MediaSource>::failure(
            sourceError("Invalid media source",
                        "source identity must not be Nil"));
    }

    if (!isValidName(info.originalFileName))
    {
        return core::errors::Result<MediaSource>::failure(
            sourceError("Invalid media source",
                        "original filename must be non-empty text"));
    }

    if (!isKnownMediaSourceType(info.sourceType))
    {
        return core::errors::Result<MediaSource>::failure(
            sourceError("Invalid media source", "source type is unknown"));
    }

    if (!isKnownMediaCategory(info.category))
    {
        return core::errors::Result<MediaSource>::failure(
            sourceError("Invalid media source", "media category is unknown"));
    }

    if (!info.location.isValid())
    {
        return core::errors::Result<MediaSource>::failure(
            sourceError("Invalid media source",
                        "source location must be valid"));
    }

    if (!info.fileIdentity.isValid())
    {
        return core::errors::Result<MediaSource>::failure(
            sourceError("Invalid media source",
                        "file identity contains invalid text"));
    }

    if (info.format.has_value() && !info.format->isValid())
    {
        return core::errors::Result<MediaSource>::failure(
            metadataError("Invalid media source",
                          "format metadata is invalid"));
    }

    if (info.duration.has_value() && info.duration->isNegative())
    {
        return core::errors::Result<MediaSource>::failure(
            metadataError("Invalid media source",
                          "duration must not be negative"));
    }

    if (!isKnownMetadataStatus(info.status))
    {
        return core::errors::Result<MediaSource>::failure(
            metadataError("Invalid media source",
                          "metadata status is unknown"));
    }

    if (info.image.has_value() && !info.image->isValid())
    {
        return core::errors::Result<MediaSource>::failure(
            metadataError("Invalid media source",
                          "image metadata is invalid"));
    }

    for (const MediaStream &stream : info.streams)
    {
        if (!stream.isValid())
        {
            return core::errors::Result<MediaSource>::failure(
                metadataError("Invalid media source",
                              "a stream contains invalid metadata"));
        }
    }

    MediaSource source(id, std::move(info));

    if (source.hasDuplicateStreamIndex())
    {
        return core::errors::Result<MediaSource>::failure(
            metadataError("Invalid media source",
                          "two streams share the same source-local index"));
    }

    return core::errors::Result<MediaSource>::success(std::move(source));
}

core::errors::Result<MediaSource> MediaSource::create(MediaSourceInfo info)
{
    const auto id = core::types::MediaSourceId::generate();

    if (!id)
    {
        return core::errors::Result<MediaSource>::failure(
            id.error().withContext("creating media source"));
    }

    return create(id.value(), std::move(info));
}

bool MediaSource::isValid() const noexcept
{
    if (!id_.isValid() || !isValidName(originalFileName_) ||
        !isKnownMediaSourceType(sourceType_) ||
        !isKnownMediaCategory(category_) || !location_.isValid() ||
        !fileIdentity_.isValid() || !isKnownMetadataStatus(status_))
    {
        return false;
    }

    if (format_.has_value() && !format_->isValid())
    {
        return false;
    }

    if (duration_.has_value() && duration_->isNegative())
    {
        return false;
    }

    if (image_.has_value() && !image_->isValid())
    {
        return false;
    }

    for (const MediaStream &stream : streams_)
    {
        if (!stream.isValid())
        {
            return false;
        }
    }

    return !hasDuplicateStreamIndex();
}

bool MediaSource::hasDuplicateStreamIndex() const noexcept
{
    for (std::size_t index = 0; index < streams_.size(); ++index)
    {
        for (std::size_t other = index + 1; other < streams_.size(); ++other)
        {
            if (streams_[index].index == streams_[other].index)
            {
                return true;
            }
        }
    }

    return false;
}

std::size_t MediaSource::streamCount(StreamType type) const noexcept
{
    std::size_t count = 0;

    for (const MediaStream &stream : streams_)
    {
        if (stream.type == type)
        {
            ++count;
        }
    }

    return count;
}

const MediaStream *MediaSource::findStream(std::uint32_t index) const noexcept
{
    for (const MediaStream &stream : streams_)
    {
        if (stream.index == index)
        {
            return &stream;
        }
    }

    return nullptr;
}

core::errors::Result<MediaSource>
MediaSource::withLocation(MediaLocation location) const
{
    if (!location.isValid())
    {
        return core::errors::Result<MediaSource>::failure(
            sourceError("Invalid media location",
                        "location must be valid before it is applied"));
    }

    MediaSource copy = *this;
    copy.location_ = std::move(location);
    return core::errors::Result<MediaSource>::success(std::move(copy));
}

core::errors::Result<MediaSource>
MediaSource::withAvailability(MediaAvailability availability) const
{
    const auto updated = location_.withAvailability(availability);

    if (!updated)
    {
        return core::errors::Result<MediaSource>::failure(updated.error());
    }

    MediaSource copy = *this;
    copy.location_ = updated.value();
    return core::errors::Result<MediaSource>::success(std::move(copy));
}

core::errors::Result<MediaSource>
MediaSource::relinked(std::filesystem::path newPath) const
{
    const auto updated = location_.relinked(std::move(newPath));

    if (!updated)
    {
        return core::errors::Result<MediaSource>::failure(updated.error());
    }

    MediaSource copy = *this;
    copy.location_ = updated.value();
    return core::errors::Result<MediaSource>::success(std::move(copy));
}

core::errors::Result<MediaSource>
MediaSource::withUpdate(const MediaSourceUpdate &update) const
{
    MediaSource copy = *this;

    if (update.category.has_value())
    {
        copy.category_ = *update.category;
    }

    if (update.format.has_value())
    {
        copy.format_ = *update.format;
    }

    if (update.duration.has_value())
    {
        copy.duration_ = *update.duration;
    }

    if (update.status.has_value())
    {
        copy.status_ = *update.status;
    }

    if (update.fileIdentity.has_value())
    {
        copy.fileIdentity_ = *update.fileIdentity;
    }

    if (update.image.has_value())
    {
        copy.image_ = *update.image;
    }

    if (update.streams.has_value())
    {
        copy.streams_ = *update.streams;
    }

    if (!copy.isValid())
    {
        return core::errors::Result<MediaSource>::failure(
            metadataError("Invalid media source update",
                          "the partial update produced invalid metadata"));
    }

    return core::errors::Result<MediaSource>::success(std::move(copy));
}

} // namespace keymist::media
