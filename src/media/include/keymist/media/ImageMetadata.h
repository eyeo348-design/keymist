#pragma once

#include "keymist/core/types/TimeValue.h"
#include "keymist/core/video/AspectRatio.h"
#include "keymist/core/video/VideoResolution.h"
#include "keymist/media/ColorMetadata.h"
#include "keymist/media/MediaTypes.h"

#include <cstdint>
#include <optional>

namespace keymist::media
{

// Animation information for an image source. A static image and an animated
// image are distinguished explicitly rather than guessed from the extension.
// No decoding or playback is implemented.
struct ImageAnimationMetadata
{
    AnimationStatus status = AnimationStatus::Unknown;
    std::optional<std::uint32_t> frameCount;
    std::optional<core::types::TimeValue> duration;
    std::optional<bool> loops;

    [[nodiscard]] bool hasAny() const noexcept
    {
        return status != AnimationStatus::Unknown || frameCount.has_value() ||
               duration.has_value() || loops.has_value();
    }

    [[nodiscard]] bool isValid() const noexcept
    {
        if (!isKnownAnimationStatus(status))
        {
            return false;
        }

        if (frameCount.has_value() && *frameCount == 0)
        {
            return false;
        }

        if (duration.has_value() && duration->isNegative())
        {
            return false;
        }

        return true;
    }

    friend bool operator==(const ImageAnimationMetadata &lhs,
                           const ImageAnimationMetadata &rhs) = default;
};

// Technical metadata for a still or animated image. VideoResolution is reused
// as the positive pixel-dimension type; it does not imply a video stream.
//
// The display aspect ratio is derivable from the dimensions and pixel aspect
// ratio and is not stored separately. Missing bit depth, alpha, orientation, or
// color values remain unknown and are never replaced by defaults.
struct ImageMetadata
{
    std::optional<core::video::VideoResolution> resolution;
    std::optional<core::video::PixelAspectRatio> pixelAspectRatio;
    std::optional<std::uint16_t> bitDepth;
    ColorMetadata color;
    ImageAlpha alpha = ImageAlpha::Unknown;
    ImageOrientation orientation = ImageOrientation::Unknown;
    ImageAnimationMetadata animation;

    [[nodiscard]] bool hasAny() const noexcept;
    [[nodiscard]] bool isValid() const noexcept;

    friend bool operator==(const ImageMetadata &lhs,
                           const ImageMetadata &rhs) = default;
};

} // namespace keymist::media
