#include "keymist/media/MediaCatalog.h"

#include "MediaError.h"

#include <utility>

namespace keymist::media
{

namespace
{

core::errors::Error catalogError(core::errors::ErrorCode code,
                                 std::string message, std::string detail)
{
    return detail::mediaError(code, std::move(message), std::move(detail));
}

} // namespace

const MediaSource *
MediaCatalog::findSource(const core::types::MediaSourceId &sourceId) const
    noexcept
{
    for (const MediaSource &source : sources_)
    {
        if (source.id() == sourceId)
        {
            return &source;
        }
    }

    return nullptr;
}

MediaSource *MediaCatalog::findSource(const core::types::MediaSourceId &sourceId)
    noexcept
{
    for (MediaSource &source : sources_)
    {
        if (source.id() == sourceId)
        {
            return &source;
        }
    }

    return nullptr;
}

bool MediaCatalog::isValid() const noexcept
{
    for (std::size_t index = 0; index < sources_.size(); ++index)
    {
        if (!sources_[index].isValid())
        {
            return false;
        }

        for (std::size_t other = index + 1; other < sources_.size(); ++other)
        {
            if (sources_[index].id() == sources_[other].id())
            {
                return false;
            }
        }
    }

    return true;
}

core::errors::Result<void> MediaCatalog::addSource(MediaSource source)
{
    if (!source.isValid())
    {
        return core::errors::Result<void>::failure(
            catalogError(core::errors::ErrorCode::InvalidMediaSource,
                         "Invalid media source",
                         "source must be valid before it is added"));
    }

    if (findSource(source.id()) != nullptr)
    {
        return core::errors::Result<void>::failure(
            catalogError(core::errors::ErrorCode::DuplicateMediaSource,
                         "Duplicate media source",
                         "a source with this identity already exists"));
    }

    sources_.push_back(std::move(source));
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaCatalog::removeSource(const core::types::MediaSourceId &sourceId)
{
    for (auto iterator = sources_.begin(); iterator != sources_.end();
         ++iterator)
    {
        if (iterator->id() == sourceId)
        {
            sources_.erase(iterator);
            return core::errors::Result<void>::success();
        }
    }

    return core::errors::Result<void>::failure(
        catalogError(core::errors::ErrorCode::UnknownMediaSource,
                     "Unknown media source",
                     "no source with this identity exists in the catalog"));
}

core::errors::Result<void>
MediaCatalog::relinkSource(const core::types::MediaSourceId &sourceId,
                           std::filesystem::path newPath)
{
    MediaSource *source = findSource(sourceId);

    if (source == nullptr)
    {
        return core::errors::Result<void>::failure(
            catalogError(core::errors::ErrorCode::UnknownMediaSource,
                         "Unknown media source",
                         "no source with this identity exists in the catalog"));
    }

    const auto updated = source->relinked(std::move(newPath));

    if (!updated)
    {
        return core::errors::Result<void>::failure(updated.error());
    }

    *source = updated.value();
    return core::errors::Result<void>::success();
}

core::errors::Result<void> MediaCatalog::setSourceAvailability(
    const core::types::MediaSourceId &sourceId, MediaAvailability availability)
{
    MediaSource *source = findSource(sourceId);

    if (source == nullptr)
    {
        return core::errors::Result<void>::failure(
            catalogError(core::errors::ErrorCode::UnknownMediaSource,
                         "Unknown media source",
                         "no source with this identity exists in the catalog"));
    }

    const auto updated = source->withAvailability(availability);

    if (!updated)
    {
        return core::errors::Result<void>::failure(updated.error());
    }

    *source = updated.value();
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaCatalog::updateSource(const core::types::MediaSourceId &sourceId,
                           const MediaSourceUpdate &update)
{
    MediaSource *source = findSource(sourceId);

    if (source == nullptr)
    {
        return core::errors::Result<void>::failure(
            catalogError(core::errors::ErrorCode::UnknownMediaSource,
                         "Unknown media source",
                         "no source with this identity exists in the catalog"));
    }

    const auto updated = source->withUpdate(update);

    if (!updated)
    {
        return core::errors::Result<void>::failure(updated.error());
    }

    *source = updated.value();
    return core::errors::Result<void>::success();
}

} // namespace keymist::media
