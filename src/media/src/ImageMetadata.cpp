#include "keymist/media/ImageMetadata.h"

namespace keymist::media
{

bool ImageMetadata::hasAny() const noexcept
{
    return resolution.has_value() || pixelAspectRatio.has_value() ||
           bitDepth.has_value() || color.hasAny() ||
           alpha != ImageAlpha::Unknown ||
           orientation != ImageOrientation::Unknown || animation.hasAny();
}

bool ImageMetadata::isValid() const noexcept
{
    if (resolution.has_value() && !resolution->isValid())
    {
        return false;
    }

    if (pixelAspectRatio.has_value() && !pixelAspectRatio->isValid())
    {
        return false;
    }

    if (bitDepth.has_value() && *bitDepth == 0)
    {
        return false;
    }

    if (!color.isValid())
    {
        return false;
    }

    if (!isKnownImageAlpha(alpha))
    {
        return false;
    }

    if (!isKnownImageOrientation(orientation))
    {
        return false;
    }

    return animation.isValid();
}

} // namespace keymist::media
