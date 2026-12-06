#include "keymist/core/video/VideoFormat.h"

#include "VideoError.h"

#include <limits>
#include <numeric>

namespace keymist::core::video
{

core::errors::Result<VideoFormat>
VideoFormat::create(VideoResolution resolution, time::FrameRate frameRate,
                    VideoScan scan, PixelAspectRatio pixelAspectRatio,
                    Colorimetry colorimetry)
{
    if (!resolution.isValid())
    {
        return core::errors::Result<VideoFormat>::failure(
            detail::videoError("Invalid video format",
                               "resolution must be valid"));
    }

    if (!frameRate.isValid())
    {
        return core::errors::Result<VideoFormat>::failure(
            detail::videoError("Invalid video format",
                               "frame rate must be valid"));
    }

    if (!scan.isValid())
    {
        return core::errors::Result<VideoFormat>::failure(
            detail::videoError("Invalid video format",
                               "scan configuration must be valid"));
    }

    if (!pixelAspectRatio.isValid())
    {
        return core::errors::Result<VideoFormat>::failure(
            detail::videoError("Invalid video format",
                               "pixel aspect ratio must be valid"));
    }

    if (!isKnownColorimetry(colorimetry))
    {
        return core::errors::Result<VideoFormat>::failure(
            detail::videoError("Invalid video format",
                               "colorimetry reference is unknown"));
    }

    return core::errors::Result<VideoFormat>::success(
        VideoFormat(resolution, frameRate, scan, pixelAspectRatio,
                    colorimetry));
}

VideoFormat VideoFormat::defaultHd1080p30()
{
    return VideoFormat(VideoResolution::fhd1080p(), time::FrameRate::rate30(),
                       VideoScan::progressive(),
                       PixelAspectRatio::squarePixels(), Colorimetry::Bt709);
}

core::errors::Result<AspectRatio> VideoFormat::displayAspectRatio() const
{
    if (!isValid())
    {
        return core::errors::Result<AspectRatio>::failure(
            detail::videoError("Invalid video format",
                               "cannot derive an aspect ratio from an invalid "
                               "format"));
    }

    const std::int64_t numerator =
        static_cast<std::int64_t>(resolution_.width()) *
        static_cast<std::int64_t>(pixelAspectRatio_.numerator());
    const std::int64_t denominator =
        static_cast<std::int64_t>(resolution_.height()) *
        static_cast<std::int64_t>(pixelAspectRatio_.denominator());

    const std::int64_t divisor = std::gcd(numerator, denominator);
    const std::int64_t reducedNumerator = numerator / divisor;
    const std::int64_t reducedDenominator = denominator / divisor;

    constexpr std::int64_t kMax =
        std::numeric_limits<std::int32_t>::max();

    if (reducedNumerator > kMax || reducedDenominator > kMax)
    {
        return core::errors::Result<AspectRatio>::failure(
            detail::videoError("Invalid aspect ratio",
                               "display aspect ratio cannot be represented"));
    }

    const auto ratio = AspectRatio::fromFraction(
        static_cast<std::int32_t>(reducedNumerator),
        static_cast<std::int32_t>(reducedDenominator));

    if (!ratio)
    {
        return core::errors::Result<AspectRatio>::failure(
            detail::videoError("Invalid aspect ratio",
                               "display aspect ratio cannot be represented"));
    }

    return core::errors::Result<AspectRatio>::success(ratio.value());
}

core::errors::Result<SourceVideoInfo>
SourceVideoInfo::create(VideoFormat format, FrameRateMode mode)
{
    if (!format.isValid())
    {
        return core::errors::Result<SourceVideoInfo>::failure(
            detail::videoError("Invalid source video info",
                               "video format must be valid"));
    }

    if (!isKnownFrameRateMode(mode))
    {
        return core::errors::Result<SourceVideoInfo>::failure(
            detail::videoError("Invalid source video info",
                               "frame-rate mode is unknown"));
    }

    return core::errors::Result<SourceVideoInfo>::success(
        SourceVideoInfo{format, mode});
}

} // namespace keymist::core::video
