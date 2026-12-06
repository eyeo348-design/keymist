#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/video/AspectRatio.h"
#include "keymist/core/video/ScanMode.h"
#include "keymist/core/video/VideoResolution.h"

#include <compare>
#include <string_view>

namespace keymist::core::video
{

// A lightweight reference to a colorimetry system. This is profile metadata,
// not a color-management implementation. It does not describe a codec,
// container, transfer function, or HDR processing pipeline.
enum class Colorimetry : int
{
    Unspecified = 0,
    Bt709 = 1,
    Bt2020 = 2,
    Bt2100Pq = 3,
    Bt2100Hlg = 4,
};

constexpr bool isKnownColorimetry(Colorimetry value) noexcept
{
    switch (value)
    {
    case Colorimetry::Unspecified:
    case Colorimetry::Bt709:
    case Colorimetry::Bt2020:
    case Colorimetry::Bt2100Pq:
    case Colorimetry::Bt2100Hlg:
        return true;
    }

    return false;
}

// True for the BT.2100 HDR variants. No HDR processing is implemented; this is
// used by capability checks to report whether the pipeline declares support.
constexpr bool isHdrColorimetry(Colorimetry value) noexcept
{
    return value == Colorimetry::Bt2100Pq ||
           value == Colorimetry::Bt2100Hlg;
}

constexpr std::string_view toString(Colorimetry value) noexcept
{
    switch (value)
    {
    case Colorimetry::Unspecified:
        return "Unspecified";
    case Colorimetry::Bt709:
        return "BT.709";
    case Colorimetry::Bt2020:
        return "BT.2020";
    case Colorimetry::Bt2100Pq:
        return "BT.2100 PQ";
    case Colorimetry::Bt2100Hlg:
        return "BT.2100 HLG";
    }

    return "UnknownColorimetry";
}

// How a source's frame rate relates to its per-frame timestamps. Constant frame
// rate media can use the nominal rate for every frame. Variable frame rate
// media must use the actual per-frame timestamps; its nominal or average rate is
// descriptive only.
enum class FrameRateMode : int
{
    Constant = 0,
    Variable = 1,
    Unknown = 2,
};

constexpr bool isKnownFrameRateMode(FrameRateMode mode) noexcept
{
    switch (mode)
    {
    case FrameRateMode::Constant:
    case FrameRateMode::Variable:
    case FrameRateMode::Unknown:
        return true;
    }

    return false;
}

constexpr std::string_view toString(FrameRateMode mode) noexcept
{
    switch (mode)
    {
    case FrameRateMode::Constant:
        return "Constant";
    case FrameRateMode::Variable:
        return "Variable";
    case FrameRateMode::Unknown:
        return "Unknown";
    }

    return "UnknownFrameRateMode";
}

// A validated bundle of video properties: resolution, exact frame rate, scan
// metadata, pixel aspect ratio, and an optional colorimetry reference.
//
// VideoFormat deliberately excludes codec, container, bit depth, transfer
// function details, and source frame-rate mode. It describes a format, not a
// media file or a rendering capability.
//
// The default value is invalid. Use create() or defaultHd1080p30().
class VideoFormat final
{
public:
    constexpr VideoFormat() noexcept = default;

    [[nodiscard]] static core::errors::Result<VideoFormat>
    create(VideoResolution resolution, time::FrameRate frameRate,
           VideoScan scan,
           PixelAspectRatio pixelAspectRatio =
               PixelAspectRatio::squarePixels(),
           Colorimetry colorimetry = Colorimetry::Unspecified);

    // 1920 x 1080, 30 fps, progressive, square pixels, BT.709 metadata.
    [[nodiscard]] static VideoFormat defaultHd1080p30();

    [[nodiscard]] constexpr const VideoResolution &resolution() const noexcept
    {
        return resolution_;
    }

    [[nodiscard]] constexpr const time::FrameRate &frameRate() const noexcept
    {
        return frameRate_;
    }

    [[nodiscard]] constexpr const VideoScan &scan() const noexcept
    {
        return scan_;
    }

    [[nodiscard]] constexpr const PixelAspectRatio &
    pixelAspectRatio() const noexcept
    {
        return pixelAspectRatio_;
    }

    [[nodiscard]] constexpr Colorimetry colorimetry() const noexcept
    {
        return colorimetry_;
    }

    // Exact display aspect ratio: (width * pixelAspectRatio) / height. Returns
    // an error when the exact result cannot be represented by Rational's
    // 32-bit components.
    [[nodiscard]] core::errors::Result<AspectRatio>
    displayAspectRatio() const;

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return resolution_.isValid() && frameRate_.isValid() &&
               scan_.isValid() && pixelAspectRatio_.isValid() &&
               isKnownColorimetry(colorimetry_);
    }

    friend constexpr bool operator==(const VideoFormat &lhs,
                                     const VideoFormat &rhs) noexcept = default;

private:
    constexpr VideoFormat(VideoResolution resolution,
                          time::FrameRate frameRate, VideoScan scan,
                          PixelAspectRatio pixelAspectRatio,
                          Colorimetry colorimetry) noexcept
        : resolution_(resolution), frameRate_(frameRate), scan_(scan),
          pixelAspectRatio_(pixelAspectRatio), colorimetry_(colorimetry)
    {
    }

    VideoResolution resolution_{};
    time::FrameRate frameRate_{};
    VideoScan scan_{};
    PixelAspectRatio pixelAspectRatio_{};
    Colorimetry colorimetry_ = Colorimetry::Unspecified;
};

// Source media metadata. This is deliberately separate from SequenceConfig:
// project settings never overwrite source information, and source information
// never becomes project settings by implication.
//
// For Variable frame rate sources, format().frameRate() is a nominal or average
// rate. The actual per-frame timestamps remain authoritative in the media layer.
// The default value is invalid. Use create().
struct SourceVideoInfo
{
    VideoFormat format;
    FrameRateMode frameRateMode = FrameRateMode::Unknown;

    [[nodiscard]] static core::errors::Result<SourceVideoInfo>
    create(VideoFormat format, FrameRateMode frameRateMode);

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return format.isValid() && isKnownFrameRateMode(frameRateMode);
    }

    [[nodiscard]] constexpr bool isVariableFrameRate() const noexcept
    {
        return frameRateMode == FrameRateMode::Variable;
    }

    [[nodiscard]] constexpr bool isConstantFrameRate() const noexcept
    {
        return frameRateMode == FrameRateMode::Constant;
    }

    friend constexpr bool operator==(const SourceVideoInfo &lhs,
                                     const SourceVideoInfo &rhs) noexcept =
        default;
};

} // namespace keymist::core::video
