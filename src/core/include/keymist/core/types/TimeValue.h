#pragma once

#include "keymist/core/errors/Result.h"

#include <compare>
#include <cstdint>
#include <limits>

namespace keymist::core::types
{

// Editing time is stored as an exact count of 1/240000-second ticks.
//
// 240 kHz was chosen because it represents common video frame durations
// exactly, including 24, 25, 30, 50, 60, 100, and 120 fps plus the fractional
// rates 24000/1001, 30000/1001, and 60000/1001. It also represents 48 kHz audio
// samples exactly (5 ticks per sample). It is not a universal media timebase:
// other sample rates and fractional seconds may need explicit conversion, and
// callers must document any rounding they introduce.
//
// Arithmetic saturates at the 64-bit limits instead of invoking signed overflow.
// Use fromSeconds() and fromMilliseconds() when an out-of-range input must be
// reported as an error.
class TimeValue final
{
public:
    constexpr TimeValue() noexcept = default;

    [[nodiscard]] static constexpr TimeValue
    fromTicks(std::int64_t ticks) noexcept
    {
        return TimeValue(ticks);
    }

    // Exact whole-second and whole-millisecond conversions. Returns an
    // InvalidArgument error when the result cannot fit in 64 bits.
    [[nodiscard]] static core::errors::Result<TimeValue>
    fromSeconds(std::int64_t seconds);

    [[nodiscard]] static core::errors::Result<TimeValue>
    fromMilliseconds(std::int64_t milliseconds);

    [[nodiscard]] constexpr std::int64_t ticks() const noexcept
    {
        return ticks_;
    }

    [[nodiscard]] constexpr bool isZero() const noexcept
    {
        return ticks_ == 0;
    }

    [[nodiscard]] constexpr bool isPositive() const noexcept
    {
        return ticks_ > 0;
    }

    [[nodiscard]] constexpr bool isNegative() const noexcept
    {
        return ticks_ < 0;
    }

    // Saturation keeps ordinary arithmetic total and predictable. Callers that
    // need to detect overflow can compare the operands before adding.
    friend constexpr TimeValue operator+(TimeValue lhs,
                                         TimeValue rhs) noexcept
    {
        constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
        constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

        if (rhs.ticks_ > 0 && lhs.ticks_ > kMax - rhs.ticks_)
        {
            return TimeValue(kMax);
        }

        if (rhs.ticks_ < 0 && lhs.ticks_ < kMin - rhs.ticks_)
        {
            return TimeValue(kMin);
        }

        return TimeValue(lhs.ticks_ + rhs.ticks_);
    }

    friend constexpr TimeValue operator-(TimeValue lhs,
                                         TimeValue rhs) noexcept
    {
        constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
        constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

        if (rhs.ticks_ > 0 && lhs.ticks_ < kMin + rhs.ticks_)
        {
            return TimeValue(kMin);
        }

        if (rhs.ticks_ < 0 && lhs.ticks_ > kMax + rhs.ticks_)
        {
            return TimeValue(kMax);
        }

        return TimeValue(lhs.ticks_ - rhs.ticks_);
    }

    // Negating the minimum value cannot be represented; it saturates to the
    // maximum value.
    friend constexpr TimeValue operator-(TimeValue value) noexcept
    {
        constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
        constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

        if (value.ticks_ == kMin)
        {
            return TimeValue(kMax);
        }

        return TimeValue(-value.ticks_);
    }

    constexpr TimeValue &operator+=(TimeValue rhs) noexcept
    {
        *this = *this + rhs;
        return *this;
    }

    constexpr TimeValue &operator-=(TimeValue rhs) noexcept
    {
        *this = *this - rhs;
        return *this;
    }

    friend constexpr bool operator==(const TimeValue &lhs,
                                     const TimeValue &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const TimeValue &lhs, const TimeValue &rhs) noexcept = default;

private:
    explicit constexpr TimeValue(std::int64_t ticks) noexcept : ticks_(ticks)
    {
    }

    std::int64_t ticks_ = 0;
};

// Ticks per second and per millisecond for the fixed editing timebase.
inline constexpr std::int64_t kTimeTicksPerSecond = 240000;
inline constexpr std::int64_t kTimeTicksPerMillisecond = 240;

} // namespace keymist::core::types
