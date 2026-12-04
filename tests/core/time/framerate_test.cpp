#include "keymist/core/time/FrameRate.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/Timebase.h"
#include "keymist/core/types/Rational.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::FrameRate;
using keymist::core::time::Timebase;
using keymist::core::types::Rational;

FrameRate frameRate(std::int32_t numerator, std::int32_t denominator)
{
    const auto result = FrameRate::fromFraction(numerator, denominator);
    EXPECT_TRUE(result);
    return result.valueOr(FrameRate{});
}

TEST(FrameRateTests, DefaultsToInvalidZeroRate)
{
    const FrameRate rate;

    EXPECT_FALSE(rate.isValid());
    EXPECT_EQ(rate.framesPerSecond(), Rational{});
}

TEST(FrameRateTests, StoresExactIntegerRate)
{
    const FrameRate rate = frameRate(25, 1);

    ASSERT_TRUE(rate.isValid());
    EXPECT_EQ(rate.framesPerSecond().numerator(), 25);
    EXPECT_EQ(rate.framesPerSecond().denominator(), 1);
}

TEST(FrameRateTests, StoresExactFractionalRate)
{
    const FrameRate rate = frameRate(30000, 1001);

    ASSERT_TRUE(rate.isValid());
    EXPECT_EQ(rate.framesPerSecond().numerator(), 30000);
    EXPECT_EQ(rate.framesPerSecond().denominator(), 1001);
}

TEST(FrameRateTests, NormalizesEquivalentFractions)
{
    const FrameRate reduced = frameRate(50, 2);
    const FrameRate integer = FrameRate::pal25();

    EXPECT_EQ(reduced, integer);
    EXPECT_EQ(reduced.framesPerSecond().numerator(), 25);
    EXPECT_EQ(reduced.framesPerSecond().denominator(), 1);
}

TEST(FrameRateTests, RejectsNonPositiveRates)
{
    const auto zeroNumerator = FrameRate::fromFraction(0, 1);
    const auto negativeNumerator = FrameRate::fromFraction(-24, 1);
    const auto zeroDenominator = FrameRate::fromFraction(24, 0);
    const auto negativeDenominator = FrameRate::fromFraction(24, -1);

    ASSERT_FALSE(zeroNumerator);
    EXPECT_EQ(zeroNumerator.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negativeNumerator);
    EXPECT_EQ(negativeNumerator.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(zeroDenominator);
    EXPECT_EQ(zeroDenominator.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negativeDenominator);
    EXPECT_EQ(negativeDenominator.error().code(), ErrorCode::InvalidArgument);
}

TEST(FrameRateTests, ProvidesCommonExactRates)
{
    EXPECT_EQ(FrameRate::film23_976().framesPerSecond(),
              Rational::fromFraction(24000, 1001).value());
    EXPECT_EQ(FrameRate::film24().framesPerSecond(),
              Rational::fromInteger(24));
    EXPECT_EQ(FrameRate::pal25().framesPerSecond(),
              Rational::fromInteger(25));
    EXPECT_EQ(FrameRate::ntsc29_97().framesPerSecond(),
              Rational::fromFraction(30000, 1001).value());
    EXPECT_EQ(FrameRate::rate30().framesPerSecond(),
              Rational::fromInteger(30));
    EXPECT_EQ(FrameRate::pal50().framesPerSecond(),
              Rational::fromInteger(50));
    EXPECT_EQ(FrameRate::ntsc59_94().framesPerSecond(),
              Rational::fromFraction(60000, 1001).value());
    EXPECT_EQ(FrameRate::rate60().framesPerSecond(),
              Rational::fromInteger(60));
}

TEST(FrameRateTests, OrdersRatesByExactValue)
{
    EXPECT_LT(FrameRate::film23_976(), FrameRate::film24());
    EXPECT_LT(FrameRate::film24(), FrameRate::pal25());
    EXPECT_LT(FrameRate::pal25(), FrameRate::ntsc29_97());
    EXPECT_LT(FrameRate::ntsc29_97(), FrameRate::rate30());
    EXPECT_LT(FrameRate::rate30(), FrameRate::pal50());
    EXPECT_LT(FrameRate::pal50(), FrameRate::ntsc59_94());
    EXPECT_LT(FrameRate::ntsc59_94(), FrameRate::rate60());
}

TEST(FrameRateTests, ComputesExactFrameDuration)
{
    const auto film24 = FrameRate::film24().frameDuration();
    const auto ntsc = FrameRate::ntsc29_97().frameDuration();
    const auto ntsc59 = FrameRate::ntsc59_94().frameDuration();

    ASSERT_TRUE(film24);
    ASSERT_TRUE(ntsc);
    ASSERT_TRUE(ntsc59);

    EXPECT_EQ(film24.value().secondsPerTick(),
              Rational::fromFraction(1, 24).value());
    EXPECT_EQ(ntsc.value().secondsPerTick(),
              Rational::fromFraction(1001, 30000).value());
    EXPECT_EQ(ntsc59.value().secondsPerTick(),
              Rational::fromFraction(1001, 60000).value());
}

TEST(FrameRateTests, FrameDurationOfCommonRatesIsValid)
{
    EXPECT_TRUE(FrameRate::film23_976().frameDuration());
    EXPECT_TRUE(FrameRate::film24().frameDuration());
    EXPECT_TRUE(FrameRate::pal25().frameDuration());
    EXPECT_TRUE(FrameRate::ntsc29_97().frameDuration());
    EXPECT_TRUE(FrameRate::rate30().frameDuration());
    EXPECT_TRUE(FrameRate::pal50().frameDuration());
    EXPECT_TRUE(FrameRate::ntsc59_94().frameDuration());
    EXPECT_TRUE(FrameRate::rate60().frameDuration());
}

TEST(FrameRateTests, InvalidRateHasNoFrameDuration)
{
    const auto duration = FrameRate{}.frameDuration();

    ASSERT_FALSE(duration);
    EXPECT_EQ(duration.error().code(), ErrorCode::InvalidArgument);
}

TEST(FrameRateTests, FrameDurationMatchesTimebaseConversion)
{
    const auto duration = FrameRate::pal25().frameDuration();
    ASSERT_TRUE(duration);

    const auto timebase = Timebase::fromSecondsPerTick(
        Rational::fromFraction(1, 25).value());
    ASSERT_TRUE(timebase);
    EXPECT_EQ(duration.value(), timebase.value());
}

} // namespace
