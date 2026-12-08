#pragma once

#include "keymist/core/time/SampleRate.h"
#include "keymist/core/time/Timebase.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/media/MediaTypes.h"

#include <cstdint>
#include <optional>
#include <string>

namespace keymist::media
{

// Technical metadata for one audio stream. Sample rate, channel count, channel
// layout, sample format, and duration are independent values; none is inferred
// from another when it is unknown.
//
// The layout may be a known standard (mono, stereo, 2.1, 5.1, 7.1) or Custom.
// When both a standard layout and a channel count are present they must agree.
//
// Audio editing, resampling, mixing, waveform generation, and playback are not
// implemented. This type only describes what a source contains.
struct AudioStreamMetadata
{
    std::optional<core::time::SampleRate> sampleRate;
    std::optional<std::uint16_t> channelCount;
    ChannelLayout channelLayout = ChannelLayout::Unknown;
    std::optional<std::uint16_t> bitDepth;
    std::optional<std::string> sampleFormat;
    std::optional<std::uint64_t> bitrateBitsPerSecond;
    std::optional<core::types::TimeValue> duration;
    std::optional<core::time::Timebase> timebase;
    std::optional<std::int64_t> sampleCount;

    [[nodiscard]] bool hasAny() const noexcept;
    [[nodiscard]] bool isValid() const noexcept;

    friend bool operator==(const AudioStreamMetadata &lhs,
                           const AudioStreamMetadata &rhs) = default;
};

} // namespace keymist::media
