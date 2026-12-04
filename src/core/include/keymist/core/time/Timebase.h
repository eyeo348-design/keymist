#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Rational.h"

#include <compare>
#include <cstdint>

namespace keymist::core::time
{

// The duration represented by one timestamp tick, stored as an exact rational
// number of seconds per tick.
//
// A timebase is a unit, not a timestamp. For example:
//   - 1/1000 means one tick is one millisecond.
//   - 1/48000 means one tick is one audio-sample interval at 48 kHz.
//   - 1001/30000 means one tick is one frame interval at 30000/1001 FPS.
//
// The default value is 0/1 and is invalid. Valid timebases have a positive
// duration. Normalization, including a positive denominator, is provided by
// Rational.
class Timebase final
{
public:
    constexpr Timebase() noexcept = default;

    // Accepts any positive rational seconds-per-tick value. Zero and negative
    // durations are rejected with ErrorCode::InvalidArgument.
    [[nodiscard]] static core::errors::Result<Timebase>
    fromSecondsPerTick(types::Rational secondsPerTick);

    // Creates a timebase with exactly the given number of ticks per second.
    // The rate must be positive.
    [[nodiscard]] static core::errors::Result<Timebase>
    fromTicksPerSecond(std::int32_t ticksPerSecond);

    // The project editing timebase: 1/240000 second per tick. This matches
    // TimeValue's fixed tick rate.
    [[nodiscard]] static Timebase project();

    // Common convenience timebases.
    [[nodiscard]] static Timebase seconds();
    [[nodiscard]] static Timebase milliseconds();

    [[nodiscard]] constexpr const types::Rational &secondsPerTick() const noexcept
    {
        return secondsPerTick_;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return secondsPerTick_.isPositive();
    }

    friend constexpr bool operator==(const Timebase &lhs,
                                     const Timebase &rhs) noexcept = default;

    // Compares the duration of one tick, not the number of ticks per second.
    friend constexpr std::strong_ordering
    operator<=>(const Timebase &lhs, const Timebase &rhs) noexcept = default;

private:
    explicit constexpr Timebase(types::Rational secondsPerTick) noexcept
        : secondsPerTick_(secondsPerTick)
    {
    }

    types::Rational secondsPerTick_{};
};

// An integer count of ticks interpreted using one specific Timebase.
//
// The tick count alone is not a time value: 1000 ticks in a millisecond
// timebase and 1000 ticks in a 48 kHz sample timebase are different durations.
// Timestamp therefore stores its timebase and never converts implicitly.
//
// Tick counts are signed so that positions before an origin, relative offsets,
// and negative media timestamps can be represented. The default value is zero
// ticks with an invalid timebase; use fromTicks() or zero() to construct a
// valid value.
class Timestamp final
{
public:
    constexpr Timestamp() noexcept = default;

    // Creates a timestamp with the given tick count and timebase. The timebase
    // must be valid. The tick count may be negative.
    [[nodiscard]] static core::errors::Result<Timestamp>
    fromTicks(std::int64_t ticks, Timebase timebase);

    // Creates a zero-tick timestamp in a valid timebase.
    [[nodiscard]] static core::errors::Result<Timestamp>
    zero(Timebase timebase);

    [[nodiscard]] constexpr std::int64_t ticks() const noexcept
    {
        return ticks_;
    }

    [[nodiscard]] constexpr const Timebase &timebase() const noexcept
    {
        return timebase_;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return timebase_.isValid();
    }

    // Adds a signed tick offset in this timestamp's own timebase. Returns an
    // error instead of wrapping on overflow or when this value is invalid.
    [[nodiscard]] core::errors::Result<Timestamp>
    offsetByTicks(std::int64_t deltaTicks) const;

    // Returns this tick count minus another tick count in the same timebase.
    // Different timebases are rejected; convert one value explicitly first.
    [[nodiscard]] core::errors::Result<std::int64_t>
    differenceInTicks(const Timestamp &other) const;

    // Compares two timestamps only when they use the same timebase. Different
    // timebases are rejected rather than compared as raw integers.
    [[nodiscard]] core::errors::Result<std::strong_ordering>
    compare(const Timestamp &other) const;

    friend constexpr bool operator==(const Timestamp &lhs,
                                     const Timestamp &rhs) noexcept = default;

private:
    constexpr Timestamp(std::int64_t ticks, Timebase timebase) noexcept
        : ticks_(ticks), timebase_(timebase)
    {
    }

    std::int64_t ticks_ = 0;
    Timebase timebase_{};
};

} // namespace keymist::core::time
