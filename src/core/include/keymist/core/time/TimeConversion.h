#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/time/SampleRate.h"
#include "keymist/core/time/Timebase.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"

#include <cstdint>
#include <string_view>

namespace keymist::core::time
{

// How an inexact conversion chooses its result. The policy is always explicit
// when the destination may not represent the source exactly.
enum class RoundingPolicy : int
{
    // Discard the fractional part and move toward zero.
    TowardZero = 0,

    // Move toward negative infinity.
    Floor = 1,

    // Move toward positive infinity.
    Ceiling = 2,

    // Choose the closest value. Exact half-way cases move away from zero.
    Nearest = 3,

    // Do not round. Return an error if the result is not exactly representable.
    Exact = 4,
};

constexpr bool isKnownRoundingPolicy(RoundingPolicy policy) noexcept
{
    switch (policy)
    {
    case RoundingPolicy::TowardZero:
    case RoundingPolicy::Floor:
    case RoundingPolicy::Ceiling:
    case RoundingPolicy::Nearest:
    case RoundingPolicy::Exact:
        return true;
    }

    return false;
}

constexpr std::string_view toString(RoundingPolicy policy) noexcept
{
    switch (policy)
    {
    case RoundingPolicy::TowardZero:
        return "TowardZero";
    case RoundingPolicy::Floor:
        return "Floor";
    case RoundingPolicy::Ceiling:
        return "Ceiling";
    case RoundingPolicy::Nearest:
        return "Nearest";
    case RoundingPolicy::Exact:
        return "Exact";
    }

    return "UnknownRoundingPolicy";
}

// Converts an integer tick count from one timebase to another using the
// requested rounding policy. The conversion is explicit: source and destination
// timebases are both required. Invalid timebases, an unknown policy, overflow,
// and an inexact Exact conversion return ErrorCode::InvalidArgument.
[[nodiscard]] core::errors::Result<std::int64_t>
convertTicks(std::int64_t sourceTicks, const Timebase &source,
             const Timebase &destination, RoundingPolicy policy);

// Converts a timestamp to another timebase. The result carries the destination
// timebase and is never produced implicitly.
[[nodiscard]] core::errors::Result<Timestamp>
convert(const Timestamp &source, const Timebase &destination,
        RoundingPolicy policy);

// Converts a media/domain timestamp into Keymist's project editing timebase
// (1/240000 second per tick).
[[nodiscard]] core::errors::Result<types::TimeValue>
toProjectTime(const Timestamp &source, RoundingPolicy policy);

// Converts project editing time into a timestamp in the requested timebase.
[[nodiscard]] core::errors::Result<Timestamp>
fromProjectTime(types::TimeValue source, const Timebase &destination,
                RoundingPolicy policy);

// Converts a zero-based frame index to a timestamp whose timebase is exactly
// one frame. Frame 0 starts at tick 0. Negative indices represent positions
// before the origin; callers decide whether such values are meaningful.
[[nodiscard]] core::errors::Result<Timestamp>
frameIndexToTimestamp(std::int64_t frameIndex, const FrameRate &frameRate);

// Converts a timestamp to the containing or nearest frame index according to
// the rounding policy. The result is an integer frame index, not a timestamp.
[[nodiscard]] core::errors::Result<std::int64_t>
timestampToFrameIndex(const Timestamp &timestamp, const FrameRate &frameRate,
                      RoundingPolicy policy);

// Converts project editing time to a frame index with an explicit policy.
[[nodiscard]] core::errors::Result<std::int64_t>
projectTimeToFrameIndex(types::TimeValue time, const FrameRate &frameRate,
                        RoundingPolicy policy);

// Converts a frame index to project editing time with an explicit policy.
[[nodiscard]] core::errors::Result<types::TimeValue>
frameIndexToProjectTime(std::int64_t frameIndex, const FrameRate &frameRate,
                        RoundingPolicy policy);

// True when the timestamp lies exactly on a frame boundary. False for an
// inexact position. Invalid inputs and overflow return an error.
[[nodiscard]] core::errors::Result<bool>
isFrameAligned(const Timestamp &timestamp, const FrameRate &frameRate);

// True when project editing time lies exactly on a frame boundary.
[[nodiscard]] core::errors::Result<bool>
isProjectTimeFrameAligned(types::TimeValue time, const FrameRate &frameRate);

// Builds the half-open project-time range [firstFrame, firstFrame + frameCount)
// for a frame rate. The count must be non-negative and both frame boundaries
// must be exactly representable in project time; otherwise an error is returned
// rather than silently rounding a range boundary.
[[nodiscard]] core::errors::Result<types::TimeRange>
frameRange(std::int64_t firstFrame, std::int64_t frameCount,
           const FrameRate &frameRate);

// Converts a zero-based audio sample index to a timestamp whose timebase is
// exactly one sample. Negative indices represent positions before the origin.
[[nodiscard]] core::errors::Result<Timestamp>
sampleIndexToTimestamp(std::int64_t sampleIndex, const SampleRate &sampleRate);

// Converts a timestamp to an audio sample index with an explicit policy.
[[nodiscard]] core::errors::Result<std::int64_t>
timestampToSampleIndex(const Timestamp &timestamp, const SampleRate &sampleRate,
                       RoundingPolicy policy);

// Converts project editing time to an audio sample index with an explicit
// policy.
[[nodiscard]] core::errors::Result<std::int64_t>
projectTimeToSampleIndex(types::TimeValue time, const SampleRate &sampleRate,
                         RoundingPolicy policy);

// Converts an audio sample index to project editing time with an explicit
// policy.
[[nodiscard]] core::errors::Result<types::TimeValue>
sampleIndexToProjectTime(std::int64_t sampleIndex, const SampleRate &sampleRate,
                         RoundingPolicy policy);

} // namespace keymist::core::time
