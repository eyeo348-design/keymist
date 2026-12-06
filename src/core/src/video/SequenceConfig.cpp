#include "keymist/core/video/SequenceConfig.h"

#include "VideoError.h"

#include <string>
#include <utility>

namespace keymist::core::video
{

core::errors::Result<SequenceConfig>
SequenceConfig::create(VideoFormat format)
{
    if (!format.isValid())
    {
        return core::errors::Result<SequenceConfig>::failure(
            detail::videoError("Invalid sequence configuration",
                               "video format must be valid"));
    }

    return core::errors::Result<SequenceConfig>::success(
        SequenceConfig(format));
}

core::errors::Result<SequenceConfig>
SequenceConfig::create(VideoResolution resolution, time::FrameRate frameRate,
                       VideoScan scan, PixelAspectRatio pixelAspectRatio,
                       Colorimetry colorimetry)
{
    const auto format = VideoFormat::create(
        resolution, frameRate, scan, pixelAspectRatio, colorimetry);

    if (!format)
    {
        return core::errors::Result<SequenceConfig>::failure(format.error());
    }

    return core::errors::Result<SequenceConfig>::success(
        SequenceConfig(format.value()));
}

SequenceConfig SequenceConfig::defaultConfig()
{
    return SequenceConfig(VideoFormat::defaultHd1080p30());
}

core::errors::Result<SequenceConfig>
SequenceConfig::fromProfile(std::string_view profileId)
{
    const VideoProfile *profile = findVideoProfile(profileId);

    if (profile == nullptr)
    {
        return core::errors::Result<SequenceConfig>::failure(
            detail::videoError("Unknown video profile",
                               "no built-in profile has id '" +
                                   std::string(profileId) + "'"));
    }

    if (!profile->format.isValid())
    {
        return core::errors::Result<SequenceConfig>::failure(
            detail::videoError("Invalid video profile",
                               "built-in profile format is invalid"));
    }

    return core::errors::Result<SequenceConfig>::success(
        SequenceConfig(profile->format));
}

core::errors::Result<SequenceConfig>
SequenceConfig::withFormat(VideoFormat format) const
{
    if (!format.isValid())
    {
        return core::errors::Result<SequenceConfig>::failure(
            detail::videoError("Invalid sequence configuration",
                               "video format must be valid"));
    }

    return core::errors::Result<SequenceConfig>::success(
        SequenceConfig(format));
}

SourceCompatibility
compareSourceToSequence(const SequenceConfig &sequence,
                        const SourceVideoInfo &source) noexcept
{
    SourceCompatibility result;

    if (!sequence.isValid() || !source.isValid())
    {
        return result;
    }

    if (source.frameRateMode == FrameRateMode::Constant)
    {
        result.frameRate =
            sequence.format().frameRate() == source.format.frameRate()
                ? FrameRateRelationship::Match
                : FrameRateRelationship::Mismatch;
    }
    else
    {
        result.frameRate = FrameRateRelationship::Unknown;
    }

    result.resolutionMatches =
        sequence.format().resolution() == source.format.resolution();
    result.pixelAspectRatioMatches =
        sequence.format().pixelAspectRatio() ==
        source.format.pixelAspectRatio();
    result.colorimetryMatches =
        sequence.format().colorimetry() == source.format.colorimetry();

    return result;
}

} // namespace keymist::core::video
