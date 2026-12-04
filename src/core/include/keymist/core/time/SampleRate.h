#pragma once

#include "keymist/core/time/Timebase.h"

#include <compare>
#include <cstdint>

namespace keymist::core::time
{

// A positive integer audio sample rate in samples per second.
//
// The sample rate is a unit, not a sample index. Sample positions are integer
// counts of sample intervals and are converted explicitly with the helpers in
// TimeConversion.h. The default value is zero and is invalid.
class SampleRate final
{
public:
    constexpr SampleRate() noexcept = default;

    // Rejects zero and negative rates with ErrorCode::InvalidArgument.
    [[nodiscard]] static core::errors::Result<SampleRate>
    fromHertz(std::int32_t hertz);

    // Common exact sample rates. These functions return valid values.
    [[nodiscard]] static SampleRate hz44100();
    [[nodiscard]] static SampleRate hz48000();
    [[nodiscard]] static SampleRate hz88200();
    [[nodiscard]] static SampleRate hz96000();

    [[nodiscard]] constexpr std::int32_t hertz() const noexcept
    {
        return hertz_;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return hertz_ > 0;
    }

    // The exact duration of one sample interval, 1/rate seconds.
    [[nodiscard]] core::errors::Result<Timebase> sampleDuration() const;

    friend constexpr bool operator==(const SampleRate &lhs,
                                     const SampleRate &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const SampleRate &lhs, const SampleRate &rhs) noexcept = default;

private:
    explicit constexpr SampleRate(std::int32_t hertz) noexcept : hertz_(hertz)
    {
    }

    std::int32_t hertz_ = 0;
};

} // namespace keymist::core::time
