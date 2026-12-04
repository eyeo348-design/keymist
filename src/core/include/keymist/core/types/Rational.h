#pragma once

#include "keymist/core/errors/Result.h"

#include <compare>
#include <cstdint>

namespace keymist::core::types
{

// An exact rational number represented as a normalized numerator/denominator
// pair. The denominator is always positive, common factors are removed, and a
// zero value is stored as 0/1.
//
// Components are 32-bit so that cross-multiplying two values for comparison
// always fits in 64 bits. This is sufficient for frame rates such as 24/1,
// 30000/1001, and 60000/1001. Values whose normalized form does not fit in
// 32 bits are rejected rather than wrapped.
//
// Use fromFraction() for external input; the default constructor is 0/1.
class Rational final
{
public:
    constexpr Rational() noexcept = default;

    // Normalizes the fraction and rejects a zero denominator or a normalized
    // value outside the 32-bit component range.
    [[nodiscard]] static core::errors::Result<Rational>
    fromFraction(std::int32_t numerator, std::int32_t denominator);

    [[nodiscard]] static constexpr Rational fromInteger(std::int32_t value) noexcept
    {
        return Rational(value, 1);
    }

    [[nodiscard]] constexpr std::int32_t numerator() const noexcept
    {
        return numerator_;
    }

    [[nodiscard]] constexpr std::int32_t denominator() const noexcept
    {
        return denominator_;
    }

    [[nodiscard]] constexpr bool isZero() const noexcept
    {
        return numerator_ == 0;
    }

    [[nodiscard]] constexpr bool isPositive() const noexcept
    {
        return numerator_ > 0;
    }

    [[nodiscard]] constexpr bool isNegative() const noexcept
    {
        return numerator_ < 0;
    }

    // Convenience conversion for display and non-authoritative calculations.
    // Time and frame logic must use the exact components, not this value.
    [[nodiscard]] constexpr double toDouble() const noexcept
    {
        return static_cast<double>(numerator_) /
               static_cast<double>(denominator_);
    }

    friend constexpr bool operator==(const Rational &lhs,
                                     const Rational &rhs) noexcept = default;

    // Denominators are positive, so cross-multiplication preserves ordering.
    // The 32-bit component range keeps both products inside 64 bits.
    friend constexpr std::strong_ordering
    operator<=>(const Rational &lhs, const Rational &rhs) noexcept
    {
        const std::int64_t left =
            static_cast<std::int64_t>(lhs.numerator_) * rhs.denominator_;
        const std::int64_t right =
            static_cast<std::int64_t>(rhs.numerator_) * lhs.denominator_;
        return left <=> right;
    }

private:
    constexpr Rational(std::int32_t numerator,
                       std::int32_t denominator) noexcept
        : numerator_(numerator), denominator_(denominator)
    {
    }

    std::int32_t numerator_ = 0;
    std::int32_t denominator_ = 1;
};

} // namespace keymist::core::types
