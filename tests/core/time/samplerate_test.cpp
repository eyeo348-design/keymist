#include "keymist/core/time/SampleRate.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Rational.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::SampleRate;
using keymist::core::types::Rational;

SampleRate sampleRate(std::int32_t hertz)
{
    const auto result = SampleRate::fromHertz(hertz);
    EXPECT_TRUE(result);
    return result.valueOr(SampleRate{});
}

TEST(SampleRateTests, DefaultsToInvalidZeroRate)
{
    const SampleRate rate;

    EXPECT_FALSE(rate.isValid());
    EXPECT_EQ(rate.hertz(), 0);
}

TEST(SampleRateTests, StoresPositiveHertz)
{
    const SampleRate rate = sampleRate(44100);

    ASSERT_TRUE(rate.isValid());
    EXPECT_EQ(rate.hertz(), 44100);
}

TEST(SampleRateTests, RejectsNonPositiveRates)
{
    const auto zero = SampleRate::fromHertz(0);
    const auto negative = SampleRate::fromHertz(-48000);

    ASSERT_FALSE(zero);
    EXPECT_EQ(zero.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negative);
    EXPECT_EQ(negative.error().code(), ErrorCode::InvalidArgument);
}

TEST(SampleRateTests, ProvidesCommonExactRates)
{
    EXPECT_EQ(SampleRate::hz44100().hertz(), 44100);
    EXPECT_EQ(SampleRate::hz48000().hertz(), 48000);
    EXPECT_EQ(SampleRate::hz88200().hertz(), 88200);
    EXPECT_EQ(SampleRate::hz96000().hertz(), 96000);
}

TEST(SampleRateTests, OrdersRatesByHertz)
{
    EXPECT_LT(SampleRate::hz44100(), SampleRate::hz48000());
    EXPECT_LT(SampleRate::hz48000(), SampleRate::hz88200());
    EXPECT_LT(SampleRate::hz88200(), SampleRate::hz96000());
}

TEST(SampleRateTests, ComputesExactSampleDuration)
{
    const auto rate44100 = SampleRate::hz44100().sampleDuration();
    const auto rate48000 = SampleRate::hz48000().sampleDuration();
    const auto rate96000 = SampleRate::hz96000().sampleDuration();

    ASSERT_TRUE(rate44100);
    ASSERT_TRUE(rate48000);
    ASSERT_TRUE(rate96000);

    EXPECT_EQ(rate44100.value().secondsPerTick(),
              Rational::fromFraction(1, 44100).value());
    EXPECT_EQ(rate48000.value().secondsPerTick(),
              Rational::fromFraction(1, 48000).value());
    EXPECT_EQ(rate96000.value().secondsPerTick(),
              Rational::fromFraction(1, 96000).value());
}

TEST(SampleRateTests, InvalidRateHasNoSampleDuration)
{
    const auto duration = SampleRate{}.sampleDuration();

    ASSERT_FALSE(duration);
    EXPECT_EQ(duration.error().code(), ErrorCode::InvalidArgument);
}

} // namespace
