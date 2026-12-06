#include "keymist/core/video/AspectRatio.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Rational.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::Rational;
using keymist::core::video::AspectRatio;
using keymist::core::video::PixelAspectRatio;

AspectRatio aspectRatio(std::int32_t numerator, std::int32_t denominator)
{
    const auto result = AspectRatio::fromFraction(numerator, denominator);
    EXPECT_TRUE(result);
    return result.valueOr(AspectRatio{});
}

PixelAspectRatio pixelAspectRatio(std::int32_t numerator,
                                  std::int32_t denominator)
{
    const auto result =
        PixelAspectRatio::fromFraction(numerator, denominator);
    EXPECT_TRUE(result);
    return result.valueOr(PixelAspectRatio{});
}

TEST(AspectRatioTests, DefaultsToInvalidZeroRatio)
{
    const AspectRatio ratio;

    EXPECT_FALSE(ratio.isValid());
    EXPECT_EQ(ratio.numerator(), 0);
    EXPECT_EQ(ratio.denominator(), 1);
    EXPECT_FALSE(ratio.isSquare());
}

TEST(AspectRatioTests, ProvidesCommonExactRatios)
{
    EXPECT_EQ(AspectRatio::widescreen16x9(), aspectRatio(16, 9));
    EXPECT_EQ(AspectRatio::vertical9x16(), aspectRatio(9, 16));
    EXPECT_EQ(AspectRatio::square1x1(), aspectRatio(1, 1));
    EXPECT_EQ(AspectRatio::classic4x3(), aspectRatio(4, 3));
    EXPECT_EQ(AspectRatio::photo3x2(), aspectRatio(3, 2));
    EXPECT_EQ(AspectRatio::cinema21x9(), aspectRatio(21, 9));
}

TEST(AspectRatioTests, NormalizesEquivalentFractions)
{
    const AspectRatio reduced = aspectRatio(32, 18);
    const AspectRatio expected = aspectRatio(16, 9);

    EXPECT_EQ(reduced, expected);
    EXPECT_EQ(reduced.numerator(), 16);
    EXPECT_EQ(reduced.denominator(), 9);
}

TEST(AspectRatioTests, DerivesRatioFromPixelDimensions)
{
    const auto landscape =
        AspectRatio::fromDimensions(1920, 1080);
    const auto portrait =
        AspectRatio::fromDimensions(1080, 1920);
    const auto square =
        AspectRatio::fromDimensions(1080, 1080);

    ASSERT_TRUE(landscape);
    EXPECT_EQ(landscape.value(), AspectRatio::widescreen16x9());
    ASSERT_TRUE(portrait);
    EXPECT_EQ(portrait.value(), AspectRatio::vertical9x16());
    ASSERT_TRUE(square);
    EXPECT_EQ(square.value(), AspectRatio::square1x1());
}

TEST(AspectRatioTests, RejectsNonPositiveFractions)
{
    const auto zeroNumerator = AspectRatio::fromFraction(0, 1);
    const auto zeroDenominator = AspectRatio::fromFraction(16, 0);
    const auto negativeNumerator = AspectRatio::fromFraction(-16, 9);
    const auto negativeDenominator = AspectRatio::fromFraction(16, -9);

    ASSERT_FALSE(zeroNumerator);
    EXPECT_EQ(zeroNumerator.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(zeroDenominator);
    EXPECT_EQ(zeroDenominator.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negativeNumerator);
    EXPECT_EQ(negativeNumerator.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negativeDenominator);
    EXPECT_EQ(negativeDenominator.error().code(), ErrorCode::InvalidArgument);
}

TEST(AspectRatioTests, RejectsNonPositiveDimensions)
{
    const auto zeroWidth = AspectRatio::fromDimensions(0, 1080);
    const auto zeroHeight = AspectRatio::fromDimensions(1920, 0);
    const auto negative = AspectRatio::fromDimensions(-1920, 1080);

    ASSERT_FALSE(zeroWidth);
    EXPECT_EQ(zeroWidth.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(zeroHeight);
    EXPECT_EQ(zeroHeight.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negative);
    EXPECT_EQ(negative.error().code(), ErrorCode::InvalidArgument);
}

TEST(AspectRatioTests, SupportsCustomRatios)
{
    const AspectRatio ultraWide = aspectRatio(239, 100);

    EXPECT_TRUE(ultraWide.isValid());
    EXPECT_EQ(ultraWide.numerator(), 239);
    EXPECT_EQ(ultraWide.denominator(), 100);
}

TEST(AspectRatioTests, OrdersRatiosByExactValue)
{
    EXPECT_LT(AspectRatio::vertical9x16(), AspectRatio::square1x1());
    EXPECT_LT(AspectRatio::square1x1(), AspectRatio::classic4x3());
    EXPECT_LT(AspectRatio::classic4x3(), AspectRatio::photo3x2());
    EXPECT_LT(AspectRatio::photo3x2(), AspectRatio::widescreen16x9());
    EXPECT_LT(AspectRatio::widescreen16x9(), AspectRatio::cinema21x9());
}

TEST(AspectRatioTests, DetectsSquareRatio)
{
    EXPECT_TRUE(AspectRatio::square1x1().isSquare());
    EXPECT_TRUE(aspectRatio(2, 2).isSquare());
    EXPECT_FALSE(AspectRatio::widescreen16x9().isSquare());
}

TEST(PixelAspectRatioTests, DefaultsToInvalidZeroRatio)
{
    const PixelAspectRatio ratio;

    EXPECT_FALSE(ratio.isValid());
    EXPECT_EQ(ratio.numerator(), 0);
    EXPECT_EQ(ratio.denominator(), 1);
}

TEST(PixelAspectRatioTests, SquarePixelsAreTheDefault)
{
    const PixelAspectRatio square = PixelAspectRatio::squarePixels();

    EXPECT_TRUE(square.isValid());
    EXPECT_TRUE(square.isSquare());
    EXPECT_EQ(square.ratio(), Rational::fromInteger(1));
}

TEST(PixelAspectRatioTests, SupportsCustomNonSquareRatios)
{
    const PixelAspectRatio ratio = pixelAspectRatio(2, 1);

    EXPECT_TRUE(ratio.isValid());
    EXPECT_FALSE(ratio.isSquare());
    EXPECT_EQ(ratio.numerator(), 2);
    EXPECT_EQ(ratio.denominator(), 1);
}

TEST(PixelAspectRatioTests, RejectsNonPositiveFractions)
{
    const auto zero = PixelAspectRatio::fromFraction(0, 1);
    const auto negative = PixelAspectRatio::fromFraction(1, -1);
    const auto zeroDenominator = PixelAspectRatio::fromFraction(1, 0);

    ASSERT_FALSE(zero);
    EXPECT_EQ(zero.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negative);
    EXPECT_EQ(negative.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(zeroDenominator);
    EXPECT_EQ(zeroDenominator.error().code(), ErrorCode::InvalidArgument);
}

} // namespace
