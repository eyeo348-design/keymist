#include "keymist/core/time/TimeConversion.h"

#include "keymist/core/errors/Error.h"

#include <cstdint>
#include <limits>
#include <numeric>
#include <string>
#include <utility>

namespace keymist::core::time
{

namespace
{

struct ScaledDivision
{
    std::uint64_t quotient = 0;
    std::uint64_t remainder = 0;
    std::uint64_t divisor = 1;
    bool negative = false;
};

struct WideDivision
{
    std::uint64_t quotient = 0;
    std::uint64_t remainder = 0;
};

core::errors::Error conversionFailure(std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   core::errors::ErrorCategory::Core,
                                   "Time conversion failed")
        .withModule("core.time")
        .withDetail(std::move(detail));
}

std::uint64_t magnitudeOf(std::int64_t value) noexcept
{
    if (value >= 0)
    {
        return static_cast<std::uint64_t>(value);
    }

    // Negating the minimum signed value is not representable. This form avoids
    // signed overflow for every input.
    return static_cast<std::uint64_t>(-(value + 1)) + 1;
}

std::uint64_t maxQuotient(bool negative) noexcept
{
    constexpr std::uint64_t kMax = static_cast<std::uint64_t>(
        std::numeric_limits<std::int64_t>::max());
    return negative ? kMax + 1 : kMax;
}

// Multiplies two 64-bit values into a 128-bit high/low pair without relying on
// a compiler-specific 128-bit integer type.
void multiplyWide(std::uint64_t lhs, std::uint64_t rhs,
                  std::uint64_t &high, std::uint64_t &low) noexcept
{
    constexpr std::uint64_t kMask = 0xFFFFFFFFULL;

    const std::uint64_t lhsLow = lhs & kMask;
    const std::uint64_t lhsHigh = lhs >> 32U;
    const std::uint64_t rhsLow = rhs & kMask;
    const std::uint64_t rhsHigh = rhs >> 32U;

    const std::uint64_t lowProduct = lhsLow * rhsLow;
    const std::uint64_t crossLowHigh = lhsLow * rhsHigh;
    const std::uint64_t crossHighLow = lhsHigh * rhsLow;
    const std::uint64_t highProduct = lhsHigh * rhsHigh;

    const std::uint64_t middle = (lowProduct >> 32U) +
                                 (crossLowHigh & kMask) +
                                 (crossHighLow & kMask);

    low = (middle << 32U) | (lowProduct & kMask);
    high = highProduct + (crossLowHigh >> 32U) +
           (crossHighLow >> 32U) + (middle >> 32U);
}

// Divides a 128-bit value by a 64-bit divisor. The caller must ensure that the
// quotient fits in 64 bits (high < divisor). The loop is bounded and avoids
// compiler extensions, so the same arithmetic is used on MSVC, GCC, and Clang.
std::uint64_t divideWide(std::uint64_t high, std::uint64_t low,
                         std::uint64_t divisor,
                         std::uint64_t &remainder) noexcept
{
    std::uint64_t quotient = 0;
    remainder = 0;

    for (int bit = 127; bit >= 0; --bit)
    {
        const std::uint64_t nextBit =
            bit >= 64 ? ((high >> (bit - 64)) & 1U)
                      : ((low >> bit) & 1U);

        const bool carry = (remainder >> 63U) != 0;
        remainder = (remainder << 1U) | nextBit;

        if (carry || remainder >= divisor)
        {
            remainder -= divisor;

            if (bit < 64)
            {
                quotient |= (std::uint64_t{1} << bit);
            }
        }
    }

    return quotient;
}

core::errors::Result<WideDivision>
multiplyDivide(std::uint64_t value, std::uint64_t factor,
               std::uint64_t divisor)
{
    std::uint64_t high = 0;
    std::uint64_t low = 0;
    multiplyWide(value, factor, high, low);

    if (high >= divisor)
    {
        return core::errors::Result<WideDivision>::failure(
            conversionFailure("conversion result is outside the 64-bit range"));
    }

    WideDivision result;
    result.quotient = divideWide(high, low, divisor, result.remainder);
    return core::errors::Result<WideDivision>::success(result);
}

core::errors::Result<ScaledDivision>
scaledDivide(std::int64_t ticks, const Timebase &source,
             const Timebase &destination)
{
    if (!source.isValid() || !destination.isValid())
    {
        return core::errors::Result<ScaledDivision>::failure(
            conversionFailure("source or destination timebase is invalid"));
    }

    const types::Rational &sourceRate = source.secondsPerTick();
    const types::Rational &destinationRate = destination.secondsPerTick();

    // seconds = ticks * sourceRate; destinationTicks = seconds /
    // destinationRate. All components are positive and at most 32 bits, so
    // each product below fits in 64 bits.
    std::uint64_t numerator =
        static_cast<std::uint64_t>(sourceRate.numerator()) *
        static_cast<std::uint64_t>(destinationRate.denominator());
    std::uint64_t denominator =
        static_cast<std::uint64_t>(sourceRate.denominator()) *
        static_cast<std::uint64_t>(destinationRate.numerator());

    const std::uint64_t common = std::gcd(numerator, denominator);
    numerator /= common;
    denominator /= common;

    const bool negative = ticks < 0;
    std::uint64_t magnitude = magnitudeOf(ticks);

    // Cancel the tick count against the denominator before the wide
    // multiplication. This keeps common conversions small and exact.
    const std::uint64_t tickCommon = std::gcd(magnitude, denominator);
    magnitude /= tickCommon;
    denominator /= tickCommon;

    const auto divided = multiplyDivide(magnitude, numerator, denominator);

    if (!divided)
    {
        return core::errors::Result<ScaledDivision>::failure(
            divided.error());
    }

    if (divided.value().quotient > maxQuotient(negative))
    {
        return core::errors::Result<ScaledDivision>::failure(
            conversionFailure("conversion result is outside the 64-bit range"));
    }

    ScaledDivision result;
    result.quotient = divided.value().quotient;
    result.remainder = divided.value().remainder;
    result.divisor = denominator;
    result.negative = negative;
    return core::errors::Result<ScaledDivision>::success(result);
}

core::errors::Result<std::int64_t>
applyRounding(const ScaledDivision &division, RoundingPolicy policy)
{
    if (!isKnownRoundingPolicy(policy))
    {
        return core::errors::Result<std::int64_t>::failure(
            conversionFailure("unknown rounding policy"));
    }

    bool increment = false;

    switch (policy)
    {
    case RoundingPolicy::TowardZero:
        break;
    case RoundingPolicy::Floor:
        increment = division.negative && division.remainder != 0;
        break;
    case RoundingPolicy::Ceiling:
        increment = !division.negative && division.remainder != 0;
        break;
    case RoundingPolicy::Nearest:
        // Exact half-way cases move away from zero. The comparison avoids
        // multiplying the remainder by two.
        increment = division.remainder >= division.divisor - division.remainder;
        break;
    case RoundingPolicy::Exact:
        if (division.remainder != 0)
        {
            return core::errors::Result<std::int64_t>::failure(
                conversionFailure("conversion is not exactly representable"));
        }
        break;
    }

    std::uint64_t quotient = division.quotient;

    if (increment)
    {
        if (quotient == maxQuotient(division.negative))
        {
            return core::errors::Result<std::int64_t>::failure(
                conversionFailure(
                    "rounded result is outside the 64-bit range"));
        }

        ++quotient;
    }

    if (division.negative)
    {
        if (quotient == maxQuotient(true))
        {
            return std::numeric_limits<std::int64_t>::min();
        }

        return -static_cast<std::int64_t>(quotient);
    }

    return static_cast<std::int64_t>(quotient);
}

} // namespace

core::errors::Result<std::int64_t>
convertTicks(std::int64_t sourceTicks, const Timebase &source,
             const Timebase &destination, RoundingPolicy policy)
{
    const auto division = scaledDivide(sourceTicks, source, destination);

    if (!division)
    {
        return core::errors::Result<std::int64_t>::failure(
            division.error());
    }

    return applyRounding(division.value(), policy);
}

core::errors::Result<Timestamp>
convert(const Timestamp &source, const Timebase &destination,
        RoundingPolicy policy)
{
    const auto ticks = convertTicks(source.ticks(), source.timebase(),
                                    destination, policy);

    if (!ticks)
    {
        return core::errors::Result<Timestamp>::failure(ticks.error());
    }

    return Timestamp::fromTicks(ticks.value(), destination);
}

core::errors::Result<types::TimeValue>
toProjectTime(const Timestamp &source, RoundingPolicy policy)
{
    const auto ticks = convertTicks(source.ticks(), source.timebase(),
                                    Timebase::project(), policy);

    if (!ticks)
    {
        return core::errors::Result<types::TimeValue>::failure(ticks.error());
    }

    return types::TimeValue::fromTicks(ticks.value());
}

core::errors::Result<Timestamp>
fromProjectTime(types::TimeValue source, const Timebase &destination,
                RoundingPolicy policy)
{
    const auto ticks = convertTicks(source.ticks(), Timebase::project(),
                                    destination, policy);

    if (!ticks)
    {
        return core::errors::Result<Timestamp>::failure(ticks.error());
    }

    return Timestamp::fromTicks(ticks.value(), destination);
}

core::errors::Result<Timestamp>
frameIndexToTimestamp(std::int64_t frameIndex, const FrameRate &frameRate)
{
    const auto duration = frameRate.frameDuration();

    if (!duration)
    {
        return core::errors::Result<Timestamp>::failure(duration.error());
    }

    return Timestamp::fromTicks(frameIndex, duration.value());
}

core::errors::Result<std::int64_t>
timestampToFrameIndex(const Timestamp &timestamp, const FrameRate &frameRate,
                      RoundingPolicy policy)
{
    const auto duration = frameRate.frameDuration();

    if (!duration)
    {
        return core::errors::Result<std::int64_t>::failure(duration.error());
    }

    return convertTicks(timestamp.ticks(), timestamp.timebase(),
                        duration.value(), policy);
}

core::errors::Result<std::int64_t>
projectTimeToFrameIndex(types::TimeValue time, const FrameRate &frameRate,
                        RoundingPolicy policy)
{
    const auto duration = frameRate.frameDuration();

    if (!duration)
    {
        return core::errors::Result<std::int64_t>::failure(duration.error());
    }

    return convertTicks(time.ticks(), Timebase::project(), duration.value(),
                        policy);
}

core::errors::Result<types::TimeValue>
frameIndexToProjectTime(std::int64_t frameIndex, const FrameRate &frameRate,
                        RoundingPolicy policy)
{
    const auto timestamp = frameIndexToTimestamp(frameIndex, frameRate);

    if (!timestamp)
    {
        return core::errors::Result<types::TimeValue>::failure(
            timestamp.error());
    }

    return toProjectTime(timestamp.value(), policy);
}

core::errors::Result<bool>
isFrameAligned(const Timestamp &timestamp, const FrameRate &frameRate)
{
    const auto duration = frameRate.frameDuration();

    if (!duration)
    {
        return core::errors::Result<bool>::failure(duration.error());
    }

    const auto division = scaledDivide(timestamp.ticks(), timestamp.timebase(),
                                       duration.value());

    if (!division)
    {
        return core::errors::Result<bool>::failure(division.error());
    }

    return core::errors::Result<bool>::success(
        division.value().remainder == 0);
}

core::errors::Result<bool>
isProjectTimeFrameAligned(types::TimeValue time, const FrameRate &frameRate)
{
    const auto duration = frameRate.frameDuration();

    if (!duration)
    {
        return core::errors::Result<bool>::failure(duration.error());
    }

    const auto division =
        scaledDivide(time.ticks(), Timebase::project(), duration.value());

    if (!division)
    {
        return core::errors::Result<bool>::failure(division.error());
    }

    return core::errors::Result<bool>::success(
        division.value().remainder == 0);
}

core::errors::Result<types::TimeRange>
frameRange(std::int64_t firstFrame, std::int64_t frameCount,
           const FrameRate &frameRate)
{
    if (frameCount < 0)
    {
        return core::errors::Result<types::TimeRange>::failure(
            conversionFailure("frame count must be non-negative"));
    }

    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();

    if (frameCount > 0 && firstFrame > kMax - frameCount)
    {
        return core::errors::Result<types::TimeRange>::failure(
            conversionFailure("frame range end is outside the 64-bit range"));
    }

    const std::int64_t endFrame = firstFrame + frameCount;

    const auto start =
        frameIndexToProjectTime(firstFrame, frameRate, RoundingPolicy::Exact);

    if (!start)
    {
        return core::errors::Result<types::TimeRange>::failure(start.error());
    }

    const auto end =
        frameIndexToProjectTime(endFrame, frameRate, RoundingPolicy::Exact);

    if (!end)
    {
        return core::errors::Result<types::TimeRange>::failure(end.error());
    }

    return types::TimeRange::fromBounds(start.value(), end.value());
}

core::errors::Result<Timestamp>
sampleIndexToTimestamp(std::int64_t sampleIndex, const SampleRate &sampleRate)
{
    const auto duration = sampleRate.sampleDuration();

    if (!duration)
    {
        return core::errors::Result<Timestamp>::failure(duration.error());
    }

    return Timestamp::fromTicks(sampleIndex, duration.value());
}

core::errors::Result<std::int64_t>
timestampToSampleIndex(const Timestamp &timestamp, const SampleRate &sampleRate,
                       RoundingPolicy policy)
{
    const auto duration = sampleRate.sampleDuration();

    if (!duration)
    {
        return core::errors::Result<std::int64_t>::failure(duration.error());
    }

    return convertTicks(timestamp.ticks(), timestamp.timebase(),
                        duration.value(), policy);
}

core::errors::Result<std::int64_t>
projectTimeToSampleIndex(types::TimeValue time, const SampleRate &sampleRate,
                         RoundingPolicy policy)
{
    const auto duration = sampleRate.sampleDuration();

    if (!duration)
    {
        return core::errors::Result<std::int64_t>::failure(duration.error());
    }

    return convertTicks(time.ticks(), Timebase::project(), duration.value(),
                        policy);
}

core::errors::Result<types::TimeValue>
sampleIndexToProjectTime(std::int64_t sampleIndex, const SampleRate &sampleRate,
                         RoundingPolicy policy)
{
    const auto timestamp = sampleIndexToTimestamp(sampleIndex, sampleRate);

    if (!timestamp)
    {
        return core::errors::Result<types::TimeValue>::failure(
            timestamp.error());
    }

    return toProjectTime(timestamp.value(), policy);
}

} // namespace keymist::core::time
