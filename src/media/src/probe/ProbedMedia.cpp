#include "keymist/media/probe/ProbedMedia.h"

#include <utility>

namespace keymist::media::probe
{

std::size_t ProbedMedia::streamCount(StreamType type) const noexcept
{
    std::size_t count = 0;

    for (const MediaStream &stream : streams)
    {
        if (stream.type == type)
        {
            ++count;
        }
    }

    return count;
}

MediaSourceUpdate toMediaSourceUpdate(const ProbedMedia &media)
{
    MediaSourceUpdate update;
    update.category = media.category;

    if (media.format.has_value())
    {
        update.format = media.format;
    }

    if (media.duration.has_value())
    {
        update.duration = media.duration;
    }

    update.status = media.status;

    if (media.fileIdentity.hasAny())
    {
        update.fileIdentity = media.fileIdentity;
    }

    if (media.image.has_value())
    {
        update.image = media.image;
    }

    if (!media.streams.empty())
    {
        update.streams = media.streams;
    }

    return update;
}

core::errors::Result<MediaSource>
applyToMediaSource(const MediaSource &source, const ProbedMedia &media)
{
    return source.withUpdate(toMediaSourceUpdate(media));
}

} // namespace keymist::media::probe
