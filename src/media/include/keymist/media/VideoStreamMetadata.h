#pragma once

#include "keymist/core/time/FrameRate.h"
#include "keymist/core/time/Timebase.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/media/ColorMetadata.h"

#include <cstdint>
#include <optional>
#include <string>

namespace keymist::media
{

// Technical metadata for one video stream. Every field is optional because a
// probe may not report it, and a missing field never becomes a default value.
//
// Frame-rate mode is stored explicitly. For Variable frame rate media the
// nominal and average rates are descriptive only; actual per-frame timestamps
// are authoritative and belong to the decoding layer, not to this model.
//
// Duration and timestampRange use Core exact time types. They are normalized
// values, not floating-point seconds.
struct VideoStreamMetadata
{
    std::optional<core::video::VideoResolution> resolution;
    std::optional<core::time::FrameRate> nominalFrameRate;
    std::optional<core::time::FrameRate> averageFrameRate;
    core::video::FrameRateMode frameRateMode =
        core::video::FrameRateMode::Unknown;
    std::optional<core::time::Timebase> timebase;
    std::optional<core::video::VideoScan> scan;
    std::optional<core::video::PixelAspectRatio> pixelAspectRatio;
    ColorMetadata color;
    std::optional<std::uint16_t> bitDepth;
    std::optional<std::string> pixelFormat;
    std::optional<std::uint64_t> bitrateBitsPerSecond;
    std::optional<core::types::TimeValue> duration;
    std::optional<core::types::TimeRange> timestampRange;

    [[nodiscard]] bool hasAny() const noexcept;
    [[nodiscard]] bool isValid() const noexcept;

    friend bool operator==(const VideoStreamMetadata &lhs,
                           const VideoStreamMetadata &rhs) = default;
};

} // namespace keymist::media
