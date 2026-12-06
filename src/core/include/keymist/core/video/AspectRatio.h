#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Rational.h"

#include <compare>
#include <cstdint>

namespace keymist::core::video
{

// An exact positive display aspect ratio such as 16/9 or 4/3.
//
// The ratio is stored as a normalized keymist::core::types::Rational, so it is
// never represented by an authoritative floating-point value. A display aspect
// ratio describes the shape of a picture; it is not a pixel width/height pair
// and is not a pixel aspect ratio.
//
// The default value is 0/1 and is invalid. Use fromFraction(), fromDimensions(),
// or a named factory to construct a valid value.
class AspectRatio final
{
public:
    constexpr AspectRatio() noexcept = default;

    // Accepts a positive numerator and denominator. Zero, negative, and
    // zero-denominator values are rejected with ErrorCode::InvalidArgument.
    [[nodiscard]] static core::errors::Result<AspectRatio>
    fromFraction(std::int32_t numerator, std::int32_t denominator);

    // Derives the exact display ratio from positive pixel dimensions.
    [[nodiscard]] static core::errors::Result<AspectRatio>
    fromDimensions(std::int32_t width, std::int32_t height);

    [[nodiscard]] static AspectRatio widescreen16x9();
    [[nodiscard]] static AspectRatio vertical9x16();
    [[nodiscard]] static AspectRatio square1x1();
    [[nodiscard]] static AspectRatio classic4x3();
    [[nodiscard]] static AspectRatio photo3x2();
    [[nodiscard]] static AspectRatio cinema21x9();

    [[nodiscard]] constexpr const types::Rational &ratio() const noexcept
    {
        return ratio_;
    }

    [[nodiscard]] constexpr std::int32_t numerator() const noexcept
    {
        return ratio_.numerator();
    }

    [[nodiscard]] constexpr std::int32_t denominator() const noexcept
    {
        return ratio_.denominator();
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return ratio_.isPositive();
    }

    [[nodiscard]] constexpr bool isSquare() const noexcept
    {
        return isValid() && ratio_.numerator() == ratio_.denominator();
    }

    friend constexpr bool operator==(const AspectRatio &lhs,
                                     const AspectRatio &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const AspectRatio &lhs, const AspectRatio &rhs) noexcept = default;

private:
    explicit constexpr AspectRatio(types::Rational ratio) noexcept : ratio_(ratio)
    {
    }

    types::Rational ratio_{};
};

// The shape of one physical pixel, independent of the display aspect ratio.
//
// Square pixels are the default for modern media. Non-square values exist for
// legacy and specialized formats. This type is deliberately distinct from
// AspectRatio so a display ratio and a pixel ratio cannot be mixed by accident.
//
// The default value is 0/1 and is invalid. Use fromFraction() or
// squarePixels() to construct a valid value.
class PixelAspectRatio final
{
public:
    constexpr PixelAspectRatio() noexcept = default;

    [[nodiscard]] static core::errors::Result<PixelAspectRatio>
    fromFraction(std::int32_t numerator, std::int32_t denominator);

    [[nodiscard]] static PixelAspectRatio squarePixels();

    [[nodiscard]] constexpr const types::Rational &ratio() const noexcept
    {
        return ratio_;
    }

    [[nodiscard]] constexpr std::int32_t numerator() const noexcept
    {
        return ratio_.numerator();
    }

    [[nodiscard]] constexpr std::int32_t denominator() const noexcept
    {
        return ratio_.denominator();
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return ratio_.isPositive();
    }

    [[nodiscard]] constexpr bool isSquare() const noexcept
    {
        return isValid() && ratio_.numerator() == ratio_.denominator();
    }

    friend constexpr bool operator==(const PixelAspectRatio &lhs,
                                     const PixelAspectRatio &rhs) noexcept =
        default;

    friend constexpr std::strong_ordering
    operator<=>(const PixelAspectRatio &lhs,
                const PixelAspectRatio &rhs) noexcept = default;

private:
    explicit constexpr PixelAspectRatio(types::Rational ratio) noexcept
        : ratio_(ratio)
    {
    }

    types::Rational ratio_{};
};

} // namespace keymist::core::video
