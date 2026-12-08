#include "keymist/media/MediaStream.h"

namespace keymist::media
{

bool MediaStream::isValid() const noexcept
{
    if (!isKnownStreamType(type) || !isKnownMetadataStatus(status))
    {
        return false;
    }

    if (codec.has_value() && !codec->isValid())
    {
        return false;
    }

    if (language.has_value() && !isValidMetadataText(*language))
    {
        return false;
    }

    if (title.has_value() && !isValidMetadataText(*title))
    {
        return false;
    }

    if (duration.has_value() && duration->isNegative())
    {
        return false;
    }

    if (bitrateBitsPerSecond.has_value() && *bitrateBitsPerSecond == 0)
    {
        return false;
    }

    switch (type)
    {
    case StreamType::Video:
        if (audio.has_value())
        {
            return false;
        }

        if (video.has_value() && !video->isValid())
        {
            return false;
        }

        break;
    case StreamType::Audio:
        if (video.has_value())
        {
            return false;
        }

        if (audio.has_value() && !audio->isValid())
        {
            return false;
        }

        break;
    case StreamType::Subtitle:
    case StreamType::Data:
    case StreamType::Unknown:
        if (video.has_value() || audio.has_value())
        {
            return false;
        }

        break;
    }

    return true;
}

} // namespace keymist::media
