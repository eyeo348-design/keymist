#include "keymist/media/AudioStreamMetadata.h"

#include "keymist/media/MediaTypes.h"

namespace keymist::media
{

bool AudioStreamMetadata::hasAny() const noexcept
{
    return sampleRate.has_value() || channelCount.has_value() ||
           channelLayout != ChannelLayout::Unknown || bitDepth.has_value() ||
           sampleFormat.has_value() || bitrateBitsPerSecond.has_value() ||
           duration.has_value() || timebase.has_value() ||
           sampleCount.has_value();
}

bool AudioStreamMetadata::isValid() const noexcept
{
    if (sampleRate.has_value() && !sampleRate->isValid())
    {
        return false;
    }

    if (channelCount.has_value() && *channelCount == 0)
    {
        return false;
    }

    if (!isKnownChannelLayout(channelLayout))
    {
        return false;
    }

    if (channelCount.has_value() &&
        !isChannelLayoutCompatible(channelLayout, *channelCount))
    {
        return false;
    }

    if (bitDepth.has_value() && *bitDepth == 0)
    {
        return false;
    }

    if (sampleFormat.has_value() && !isValidMetadataText(*sampleFormat))
    {
        return false;
    }

    if (bitrateBitsPerSecond.has_value() && *bitrateBitsPerSecond == 0)
    {
        return false;
    }

    if (duration.has_value() && duration->isNegative())
    {
        return false;
    }

    if (timebase.has_value() && !timebase->isValid())
    {
        return false;
    }

    if (sampleCount.has_value() && *sampleCount < 0)
    {
        return false;
    }

    return true;
}

} // namespace keymist::media
