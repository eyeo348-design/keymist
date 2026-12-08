#include "keymist/media/VideoStreamMetadata.h"

#include "keymist/media/MediaTypes.h"

namespace keymist::media
{

bool VideoStreamMetadata::hasAny() const noexcept
{
    return resolution.has_value() || nominalFrameRate.has_value() ||
           averageFrameRate.has_value() ||
           frameRateMode != core::video::FrameRateMode::Unknown ||
           timebase.has_value() || scan.has_value() ||
           pixelAspectRatio.has_value() || color.hasAny() ||
           bitDepth.has_value() || pixelFormat.has_value() ||
           bitrateBitsPerSecond.has_value() || duration.has_value() ||
           timestampRange.has_value();
}

bool VideoStreamMetadata::isValid() const noexcept
{
    if (resolution.has_value() && !resolution->isValid())
    {
        return false;
    }

    if (nominalFrameRate.has_value() && !nominalFrameRate->isValid())
    {
        return false;
    }

    if (averageFrameRate.has_value() && !averageFrameRate->isValid())
    {
        return false;
    }

    if (!core::video::isKnownFrameRateMode(frameRateMode))
    {
        return false;
    }

    if (timebase.has_value() && !timebase->isValid())
    {
        return false;
    }

    if (scan.has_value() && !scan->isValid())
    {
        return false;
    }

    if (pixelAspectRatio.has_value() && !pixelAspectRatio->isValid())
    {
        return false;
    }

    if (!color.isValid())
    {
        return false;
    }

    if (bitDepth.has_value() && *bitDepth == 0)
    {
        return false;
    }

    if (pixelFormat.has_value() && !isValidMetadataText(*pixelFormat))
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

    return true;
}

} // namespace keymist::media
