#include "keymist/core/types/Rational.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::Rational;

TEST(RationalTests, DefaultsToZeroOverOne)
{
    const Rational value;

    EXPECT_EQ(value.numerator(), 0);
    EXPECT_EQ(value.denominator(), 1);
    EXPECT_TRUE(value.isZero());
    EXPECT_FALSE(value.isPositive());
    EXPECT_FALSE(value.isNegative());
}

TEST(RationalTests, NormalizesSignAndCommonFactors)
{
    const auto half = Rational::fromFraction(2, 4);
    const auto negativeHalf = Rational::fromFraction(2, -4);
    const auto doubleNegative = Rational::fromFraction(-2, -4);

    ASSERT_TRUE(half);
    ASSERT_TRUE(negativeHalf);
    ASSERT_TRUE(doubleNegative);

    EXPECT_EQ(half.value().numerator(), 1);
    EXPECT_EQ(half.value().denominator(), 2);

    EXPECT_EQ(negativeHalf.value().numerator(), -1);
    EXPECT_EQ(negativeHalf.value().denominator(), 2);

    EXPECT_EQ(doubleNegative.value().numerator(), 1);
    EXPECT_EQ(doubleNegative.value().denominator(), 2);
}

TEST(RationalTests, ZeroNumeratorNormalizesToOneDenominator)
{
    const auto value = Rational::fromFraction(0, -5);

    ASSERT_TRUE(value);
    EXPECT_EQ(value.value().numerator(), 0);
    EXPECT_EQ(value.value().denominator(), 1);
    EXPECT_TRUE(value.value().isZero());
}

TEST(RationalTests, RejectsZeroDenominator)
{
    const auto value = Rational::fromFraction(1, 0);

    ASSERT_FALSE(value);
    EXPECT_EQ(value.error().code(), ErrorCode::InvalidArgument);
}

TEST(RationalTests, RejectsNormalizedValuesOutsideComponentRange)
{
    const auto overflowedNumerator =
        Rational::fromFraction(std::numeric_limits<std::int32_t>::min(), -1);
    const auto overflowedDenominator =
        Rational::fromFraction(1, std::numeric_limits<std::int32_t>::min());

    ASSERT_FALSE(overflowedNumerator);
    EXPECT_EQ(overflowedNumerator.error().code(), ErrorCode::InvalidArgument);

    ASSERT_FALSE(overflowedDenominator);
    EXPECT_EQ(overflowedDenominator.error().code(), ErrorCode::InvalidArgument);
}

TEST(RationalTests, SupportsFractionalFrameRates)
{
    const auto ntscFilm = Rational::fromFraction(24000, 1001);
    const auto ntsc = Rational::fromFraction(30000, 1001);
    const auto ntscDouble = Rational::fromFraction(60000, 1001);

    ASSERT_TRUE(ntscFilm);
    ASSERT_TRUE(ntsc);
    ASSERT_TRUE(ntscDouble);

    EXPECT_EQ(ntscFilm.value().numerator(), 24000);
    EXPECT_EQ(ntscFilm.value().denominator(), 1001);
    EXPECT_EQ(ntsc.value().numerator(), 30000);
    EXPECT_EQ(ntsc.value().denominator(), 1001);
    EXPECT_EQ(ntscDouble.value().numerator(), 60000);
    EXPECT_EQ(ntscDouble.value().denominator(), 1001);
}

TEST(RationalTests, ComparesPositiveAndNegativeValues)
{
    const auto half = Rational::fromFraction(1, 2);
    const auto twoThirds = Rational::fromFraction(2, 3);
    const auto negativeHalf = Rational::fromFraction(-1, 2);
    const auto negativeTwoThirds = Rational::fromFraction(-2, 3);
    const auto third = Rational::fromFraction(1, 3);

    ASSERT_TRUE(half);
    ASSERT_TRUE(twoThirds);
    ASSERT_TRUE(negativeHalf);
    ASSERT_TRUE(negativeTwoThirds);
    ASSERT_TRUE(third);

    EXPECT_LT(half.value(), twoThirds.value());
    EXPECT_GT(negativeHalf.value(), negativeTwoThirds.value());
    EXPECT_LT(negativeHalf.value(), third.value());
    EXPECT_EQ(half.value(), Rational::fromFraction(4, 8).value());
}

TEST(RationalTests, HandlesExtremeComponentsWithoutOverflow)
{
    const Rational maximum =
        Rational::fromInteger(std::numeric_limits<std::int32_t>::max());
    const auto halfMaximum = Rational::fromFraction(
        std::numeric_limits<std::int32_t>::max(), 2);
    const Rational minimum =
        Rational::fromInteger(std::numeric_limits<std::int32_t>::min());
    const auto halfMinimum = Rational::fromFraction(
        std::numeric_limits<std::int32_t>::min(), 2);

    ASSERT_TRUE(halfMaximum);
    ASSERT_TRUE(halfMinimum);

    EXPECT_GT(maximum, halfMaximum.value());
    EXPECT_LT(minimum, halfMinimum.value());
}

TEST(RationalTests, ConvertsToDoubleForDisplayOnly)
{
    const auto quarter = Rational::fromFraction(1, 4);

    ASSERT_TRUE(quarter);
    EXPECT_DOUBLE_EQ(quarter.value().toDouble(), 0.25);
}

} // namespace
