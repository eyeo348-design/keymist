#pragma once

#include "keymist/core/time/Timebase.h"
#include "keymist/core/types/Rational.h"

#include <compare>
#include <cstdint>

namespace keymist::core::time
{

// An exact rational video frame rate in frames per second.
//
// Fractional rates remain rational: 24000/1001, 30000/1001, and 60000/1001 are
// not stored as rounded decimal values. The default value is 0/1 and is
// invalid; valid rates are positive.
class FrameRate final
{
public:
    constexpr FrameRate() noexcept = default;

    // Accepts any positive rational frames-per-second value. Zero, negative,
    // and zero-denominator values are rejected with ErrorCode::InvalidArgument.
    [[nodiscard]] static core::errors::Result<FrameRate>
    fromFraction(std::int32_t numerator, std::int32_t denominator);

    // Common exact rates. These functions return valid values and do not fail.
    [[nodiscard]] static FrameRate film23_976(); // 24000/1001
    [[nodiscard]] static FrameRate film24();     // 24/1
    [[nodiscard]] static FrameRate pal25();      // 25/1
    [[nodiscard]] static FrameRate ntsc29_97();  // 30000/1001
    [[nodiscard]] static FrameRate rate30();     // 30/1
    [[nodiscard]] static FrameRate rate48();     // 48/1
    [[nodiscard]] static FrameRate pal50();      // 50/1
    [[nodiscard]] static FrameRate ntsc59_94();  // 60000/1001
    [[nodiscard]] static FrameRate rate60();     // 60/1
    [[nodiscard]] static FrameRate rate100();    // 100/1
    [[nodiscard]] static FrameRate ntsc119_88(); // 120000/1001
    [[nodiscard]] static FrameRate rate120();    // 120/1

    [[nodiscard]] constexpr const types::Rational &framesPerSecond() const noexcept
    {
        return framesPerSecond_;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return framesPerSecond_.isPositive();
    }

    // The exact duration of one frame. For example, 30000/1001 FPS yields
    // 1001/30000 seconds per frame.
    [[nodiscard]] core::errors::Result<Timebase> frameDuration() const;

    friend constexpr bool operator==(const FrameRate &lhs,
                                     const FrameRate &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const FrameRate &lhs, const FrameRate &rhs) noexcept = default;

private:
    explicit constexpr FrameRate(types::Rational framesPerSecond) noexcept
        : framesPerSecond_(framesPerSecond)
    {
    }

    types::Rational framesPerSecond_{};
};

} // namespace keymist::core::time
