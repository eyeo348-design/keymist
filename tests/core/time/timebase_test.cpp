#include "keymist/core/time/Timebase.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Rational.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::Timebase;
using keymist::core::time::Timestamp;
using keymist::core::types::Rational;

Timebase timebaseFromRate(std::int32_t ticksPerSecond)
{
    const auto result = Timebase::fromTicksPerSecond(ticksPerSecond);
    EXPECT_TRUE(result);
    return result.valueOr(Timebase{});
}

Timebase timebaseFromFraction(std::int32_t numerator, std::int32_t denominator)
{
    const auto rational = Rational::fromFraction(numerator, denominator);
    EXPECT_TRUE(rational);

    const auto result =
        Timebase::fromSecondsPerTick(rational.valueOr(Rational{}));
    EXPECT_TRUE(result);
    return result.valueOr(Timebase{});
}

Timestamp timestamp(std::int64_t ticks, Timebase timebase)
{
    const auto result = Timestamp::fromTicks(ticks, timebase);
    EXPECT_TRUE(result);
    return result.valueOr(Timestamp{});
}

TEST(TimebaseTests, DefaultsToInvalidZeroDuration)
{
    const Timebase timebase;

    EXPECT_FALSE(timebase.isValid());
    EXPECT_EQ(timebase.secondsPerTick(), Rational{});
}

TEST(TimebaseTests, CreatesFromTicksPerSecond)
{
    const Timebase milliseconds = timebaseFromRate(1000);
    const Timebase audio = timebaseFromRate(48000);

    ASSERT_TRUE(milliseconds.isValid());
    ASSERT_TRUE(audio.isValid());

    EXPECT_EQ(milliseconds.secondsPerTick().numerator(), 1);
    EXPECT_EQ(milliseconds.secondsPerTick().denominator(), 1000);
    EXPECT_EQ(audio.secondsPerTick().numerator(), 1);
    EXPECT_EQ(audio.secondsPerTick().denominator(), 48000);
}

TEST(TimebaseTests, NormalizesFractionalTimebases)
{
    const Timebase timebase = timebaseFromFraction(2, 2000);

    EXPECT_EQ(timebase.secondsPerTick().numerator(), 1);
    EXPECT_EQ(timebase.secondsPerTick().denominator(), 1000);
}

TEST(TimebaseTests, RejectsZeroAndNegativeDurations)
{
    const auto zero = Timebase::fromSecondsPerTick(Rational{});
    const auto negative = Timebase::fromSecondsPerTick(
        Rational::fromFraction(-1, 1000).value());
    const auto zeroRate = Timebase::fromTicksPerSecond(0);
    const auto negativeRate = Timebase::fromTicksPerSecond(-1000);

    ASSERT_FALSE(zero);
    EXPECT_EQ(zero.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negative);
    EXPECT_EQ(negative.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(zeroRate);
    EXPECT_EQ(zeroRate.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negativeRate);
    EXPECT_EQ(negativeRate.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimebaseTests, ProvidesCommonTimebases)
{
    const Timebase project = Timebase::project();
    const Timebase milliseconds = Timebase::milliseconds();
    const Timebase seconds = Timebase::seconds();

    ASSERT_TRUE(project.isValid());
    ASSERT_TRUE(milliseconds.isValid());
    ASSERT_TRUE(seconds.isValid());

    EXPECT_EQ(project.secondsPerTick().numerator(), 1);
    EXPECT_EQ(project.secondsPerTick().denominator(), 240000);
    EXPECT_EQ(milliseconds.secondsPerTick().numerator(), 1);
    EXPECT_EQ(milliseconds.secondsPerTick().denominator(), 1000);
    EXPECT_EQ(seconds.secondsPerTick().numerator(), 1);
    EXPECT_EQ(seconds.secondsPerTick().denominator(), 1);

    EXPECT_EQ(project, timebaseFromRate(240000));
    EXPECT_EQ(project, timebaseFromFraction(1, 240000));
    EXPECT_EQ(milliseconds, timebaseFromRate(1000));
    EXPECT_EQ(seconds, timebaseFromRate(1));
}

TEST(TimebaseTests, ComparesTickDurations)
{
    const Timebase project = Timebase::project();
    const Timebase milliseconds = Timebase::milliseconds();
    const Timebase seconds = Timebase::seconds();
    const Timebase equivalentMilliseconds = timebaseFromFraction(2, 2000);

    EXPECT_EQ(milliseconds, equivalentMilliseconds);
    EXPECT_LT(project, milliseconds);
    EXPECT_LT(milliseconds, seconds);
    EXPECT_GT(seconds, project);
}

TEST(TimestampTests, DefaultsToInvalid)
{
    const Timestamp timestamp;

    EXPECT_FALSE(timestamp.isValid());
    EXPECT_EQ(timestamp.ticks(), std::int64_t{0});
}

TEST(TimestampTests, PreservesTicksAndTimebase)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timestamp zero = timestamp(0, milliseconds);
    const Timestamp positive = timestamp(1234, milliseconds);
    const Timestamp negative = timestamp(-1234, milliseconds);

    EXPECT_TRUE(zero.isValid());
    EXPECT_EQ(zero.ticks(), std::int64_t{0});
    EXPECT_EQ(zero.timebase(), milliseconds);
    EXPECT_EQ(positive.ticks(), std::int64_t{1234});
    EXPECT_EQ(negative.ticks(), std::int64_t{-1234});
}

TEST(TimestampTests, RejectsInvalidTimebase)
{
    const auto result = Timestamp::fromTicks(10, Timebase{});

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimestampTests, EqualityIncludesTimebase)
{
    const Timestamp milliseconds = timestamp(1000, Timebase::milliseconds());
    const Timestamp audio = timestamp(1000, timebaseFromRate(48000));

    EXPECT_EQ(milliseconds,
              timestamp(1000, Timebase::milliseconds()));
    EXPECT_NE(milliseconds, audio);
}

TEST(TimestampTests, ComparesOnlyWithinOneTimebase)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timestamp earlier = timestamp(-5, milliseconds);
    const Timestamp zero = timestamp(0, milliseconds);
    const Timestamp later = timestamp(5, milliseconds);

    const auto first = earlier.compare(zero);
    const auto second = zero.compare(later);
    const auto third = later.compare(earlier);

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(third);

    EXPECT_TRUE(first.value() < 0);
    EXPECT_TRUE(second.value() < 0);
    EXPECT_TRUE(third.value() > 0);

    const auto different = zero.compare(timestamp(0, Timebase::project()));
    ASSERT_FALSE(different);
    EXPECT_EQ(different.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimestampTests, OffsetsTicksWithOverflowDetection)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timestamp value = timestamp(10, milliseconds);

    const auto later = value.offsetByTicks(5);
    const auto earlier = value.offsetByTicks(-15);

    ASSERT_TRUE(later);
    ASSERT_TRUE(earlier);
    EXPECT_EQ(later.value().ticks(), std::int64_t{15});
    EXPECT_EQ(earlier.value().ticks(), std::int64_t{-5});

    const Timestamp maximum =
        timestamp(std::numeric_limits<std::int64_t>::max(), milliseconds);
    const Timestamp minimum =
        timestamp(std::numeric_limits<std::int64_t>::min(), milliseconds);

    EXPECT_FALSE(maximum.offsetByTicks(1));
    EXPECT_FALSE(minimum.offsetByTicks(-1));
}

TEST(TimestampTests, ComputesTickDifferences)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timestamp ten = timestamp(10, milliseconds);
    const Timestamp four = timestamp(4, milliseconds);
    const Timestamp negative = timestamp(-5, milliseconds);

    const auto forward = ten.differenceInTicks(four);
    const auto backward = negative.differenceInTicks(ten);

    ASSERT_TRUE(forward);
    ASSERT_TRUE(backward);
    EXPECT_EQ(forward.value(), std::int64_t{6});
    EXPECT_EQ(backward.value(), std::int64_t{-15});

    const auto different = ten.differenceInTicks(timestamp(4, Timebase::project()));
    ASSERT_FALSE(different);
    EXPECT_EQ(different.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimestampTests, DetectsDifferenceOverflow)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timestamp maximum =
        timestamp(std::numeric_limits<std::int64_t>::max(), milliseconds);
    const Timestamp minimum =
        timestamp(std::numeric_limits<std::int64_t>::min(), milliseconds);
    const Timestamp minusOne = timestamp(-1, milliseconds);

    EXPECT_FALSE(maximum.differenceInTicks(minusOne));
    EXPECT_FALSE(minimum.differenceInTicks(timestamp(1, milliseconds)));
}

} // namespace
