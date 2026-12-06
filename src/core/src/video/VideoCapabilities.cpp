#include "keymist/core/video/VideoCapabilities.h"

#include "VideoError.h"
#include "keymist/core/video/VideoStandards.h"

#include <string>

namespace keymist::core::video
{

VideoCapabilities VideoCapabilities::keymist01Defaults()
{
    return VideoCapabilities(true, 1920, std::int64_t{1920} * 1080,
                             time::FrameRate::rate60(), false, false, false,
                             false);
}

VideoCapabilities VideoCapabilities::unknown()
{
    return VideoCapabilities(false, 0, 0, time::FrameRate{}, false, false,
                             false, false);
}

core::errors::Result<VideoCapabilities>
VideoCapabilities::fromLimits(std::int32_t maxDimension,
                              std::int64_t maxPixelCount,
                              time::FrameRate maxFrameRate,
                              bool supportsInterlaced, bool supportsPsf,
                              bool supportsNonSquarePixels, bool supportsHdr)
{
    if (maxDimension <= 0)
    {
        return core::errors::Result<VideoCapabilities>::failure(
            detail::videoError("Invalid video capability limits",
                               "maximum dimension must be positive"));
    }

    if (maxPixelCount <= 0)
    {
        return core::errors::Result<VideoCapabilities>::failure(
            detail::videoError("Invalid video capability limits",
                               "maximum pixel count must be positive"));
    }

    if (!maxFrameRate.isValid())
    {
        return core::errors::Result<VideoCapabilities>::failure(
            detail::videoError("Invalid video capability limits",
                               "maximum frame rate must be valid"));
    }

    return core::errors::Result<VideoCapabilities>::success(
        VideoCapabilities(true, maxDimension, maxPixelCount, maxFrameRate,
                          supportsInterlaced, supportsPsf,
                          supportsNonSquarePixels, supportsHdr));
}

CapabilityAssessment
VideoCapabilities::assess(const VideoFormat &format) const
{
    if (!format.isValid())
    {
        return {CapabilityStatus::Invalid,
                "video format is invalid or incomplete"};
    }

    if (!known_)
    {
        return {CapabilityStatus::Unknown,
                "pipeline capability information is unavailable"};
    }

    const VideoResolution &resolution = format.resolution();

    if (resolution.width() > maxDimension_ ||
        resolution.height() > maxDimension_)
    {
        return {CapabilityStatus::Unsupported,
                "resolution exceeds the " + std::to_string(maxDimension_) +
                    "-pixel dimension limit"};
    }

    if (resolution.pixelCount() > maxPixelCount_)
    {
        return {CapabilityStatus::Unsupported,
                "resolution exceeds the " + std::to_string(maxPixelCount_) +
                    "-pixel limit"};
    }

    if (format.frameRate() > maxFrameRate_)
    {
        return {CapabilityStatus::Unsupported,
                "frame rate exceeds the " + frameRateDisplayLabel(maxFrameRate_) +
                    " limit"};
    }

    if (format.scan().isInterlaced() && !supportsInterlaced_)
    {
        return {CapabilityStatus::Unsupported,
                "interlaced scan is not supported"};
    }

    if (format.scan().isPsf() && !supportsPsf_)
    {
        return {CapabilityStatus::Unsupported,
                "PsF scan is not supported"};
    }

    if (!format.pixelAspectRatio().isSquare() && !supportsNonSquarePixels_)
    {
        return {CapabilityStatus::Unsupported,
                "non-square pixel aspect ratios are not supported"};
    }

    if (isHdrColorimetry(format.colorimetry()) && !supportsHdr_)
    {
        return {CapabilityStatus::Unsupported,
                "HDR colorimetry is not supported"};
    }

    return {CapabilityStatus::Supported,
            "configuration is within the declared capability limits"};
}

} // namespace keymist::core::video
