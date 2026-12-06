#include "keymist/core/video/AspectRatio.h"

#include "VideoError.h"

namespace keymist::core::video
{

core::errors::Result<AspectRatio>
AspectRatio::fromFraction(std::int32_t numerator, std::int32_t denominator)
{
    if (numerator <= 0 || denominator <= 0)
    {
        return core::errors::Result<AspectRatio>::failure(
            detail::videoError("Invalid aspect ratio",
                               "numerator and denominator must be positive"));
    }

    const auto rational =
        types::Rational::fromFraction(numerator, denominator);

    if (!rational)
    {
        return core::errors::Result<AspectRatio>::failure(
            detail::videoError("Invalid aspect ratio",
                               "ratio cannot be represented exactly"));
    }

    return core::errors::Result<AspectRatio>::success(
        AspectRatio(rational.value()));
}

core::errors::Result<AspectRatio>
AspectRatio::fromDimensions(std::int32_t width, std::int32_t height)
{
    if (width <= 0 || height <= 0)
    {
        return core::errors::Result<AspectRatio>::failure(
            detail::videoError("Invalid aspect ratio",
                               "width and height must be positive"));
    }

    return fromFraction(width, height);
}

AspectRatio AspectRatio::widescreen16x9()
{
    return AspectRatio(types::Rational::fromFraction(16, 9).value());
}

AspectRatio AspectRatio::vertical9x16()
{
    return AspectRatio(types::Rational::fromFraction(9, 16).value());
}

AspectRatio AspectRatio::square1x1()
{
    return AspectRatio(types::Rational::fromInteger(1));
}

AspectRatio AspectRatio::classic4x3()
{
    return AspectRatio(types::Rational::fromFraction(4, 3).value());
}

AspectRatio AspectRatio::photo3x2()
{
    return AspectRatio(types::Rational::fromFraction(3, 2).value());
}

AspectRatio AspectRatio::cinema21x9()
{
    return AspectRatio(types::Rational::fromFraction(21, 9).value());
}

core::errors::Result<PixelAspectRatio>
PixelAspectRatio::fromFraction(std::int32_t numerator,
                               std::int32_t denominator)
{
    if (numerator <= 0 || denominator <= 0)
    {
        return core::errors::Result<PixelAspectRatio>::failure(
            detail::videoError("Invalid pixel aspect ratio",
                               "numerator and denominator must be positive"));
    }

    const auto rational =
        types::Rational::fromFraction(numerator, denominator);

    if (!rational)
    {
        return core::errors::Result<PixelAspectRatio>::failure(
            detail::videoError("Invalid pixel aspect ratio",
                               "ratio cannot be represented exactly"));
    }

    return core::errors::Result<PixelAspectRatio>::success(
        PixelAspectRatio(rational.value()));
}

PixelAspectRatio PixelAspectRatio::squarePixels()
{
    return PixelAspectRatio(types::Rational::fromInteger(1));
}

} // namespace keymist::core::video
