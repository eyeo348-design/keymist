#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/core/video/VideoStandards.h"

#include <string_view>

namespace keymist::core::video
{

// Project-level sequence settings. This describes the project, not the source
// media. SourceVideoInfo is kept separate and is never overwritten by a
// sequence configuration.
//
// The default value is invalid. Use create(), defaultConfig(), or
// fromProfile().
class SequenceConfig final
{
public:
    constexpr SequenceConfig() noexcept = default;

    [[nodiscard]] static core::errors::Result<SequenceConfig>
    create(VideoFormat format);

    [[nodiscard]] static core::errors::Result<SequenceConfig>
    create(VideoResolution resolution, time::FrameRate frameRate,
           VideoScan scan,
           PixelAspectRatio pixelAspectRatio =
               PixelAspectRatio::squarePixels(),
           Colorimetry colorimetry = Colorimetry::Unspecified);

    // 1920 x 1080, 30 fps, progressive, square pixels, BT.709 metadata.
    [[nodiscard]] static SequenceConfig defaultConfig();

    // Looks up a built-in profile by stable id. Unknown ids are errors.
    [[nodiscard]] static core::errors::Result<SequenceConfig>
    fromProfile(std::string_view profileId);

    [[nodiscard]] constexpr const VideoFormat &format() const noexcept
    {
        return format_;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return format_.isValid();
    }

    // Returns a new sequence configuration with the given format. This does not
    // reinterpret existing timeline positions or frame indices; changing a
    // sequence after content exists is a future explicit migration policy.
    [[nodiscard]] core::errors::Result<SequenceConfig>
    withFormat(VideoFormat format) const;

    friend constexpr bool operator==(const SequenceConfig &lhs,
                                     const SequenceConfig &rhs) noexcept =
        default;

private:
    explicit constexpr SequenceConfig(VideoFormat format) noexcept
        : format_(format)
    {
    }

    VideoFormat format_{};
};

enum class FrameRateRelationship : int
{
    Match = 0,
    Mismatch = 1,
    Unknown = 2,
};

constexpr std::string_view toString(FrameRateRelationship value) noexcept
{
    switch (value)
    {
    case FrameRateRelationship::Match:
        return "Match";
    case FrameRateRelationship::Mismatch:
        return "Mismatch";
    case FrameRateRelationship::Unknown:
        return "Unknown";
    }

    return "UnknownFrameRateRelationship";
}

// The relationship between source metadata and project sequence settings. A
// mismatch is descriptive only; it does not imply a playback-speed change or
// any particular frame-rate conversion.
struct SourceCompatibility
{
    FrameRateRelationship frameRate = FrameRateRelationship::Unknown;
    bool resolutionMatches = false;
    bool pixelAspectRatioMatches = false;
    bool colorimetryMatches = false;

    friend constexpr bool operator==(const SourceCompatibility &lhs,
                                     const SourceCompatibility &rhs) noexcept =
        default;
};

// Compares source metadata with sequence settings. For Variable or Unknown
// source frame-rate modes the frame-rate relationship is Unknown because a
// nominal or average rate is not authoritative for every frame.
[[nodiscard]] SourceCompatibility
compareSourceToSequence(const SequenceConfig &sequence,
                        const SourceVideoInfo &source) noexcept;

// Identifies a future source-to-sequence conversion strategy. No conversion
// algorithm is implemented in this module.
enum class FrameRateConversionStrategy : int
{
    None = 0,
    Duplicate = 1,
    Drop = 2,
    Blend = 3,
    MotionCompensated = 4,
};

constexpr std::string_view
toString(FrameRateConversionStrategy strategy) noexcept
{
    switch (strategy)
    {
    case FrameRateConversionStrategy::None:
        return "None";
    case FrameRateConversionStrategy::Duplicate:
        return "Duplicate";
    case FrameRateConversionStrategy::Drop:
        return "Drop";
    case FrameRateConversionStrategy::Blend:
        return "Blend";
    case FrameRateConversionStrategy::MotionCompensated:
        return "MotionCompensated";
    }

    return "UnknownFrameRateConversionStrategy";
}

} // namespace keymist::core::video
