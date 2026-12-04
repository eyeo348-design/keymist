#include "keymist/core/types/TimeValue.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::TimeValue;
using keymist::core::types::kTimeTicksPerMillisecond;
using keymist::core::types::kTimeTicksPerSecond;

TEST(TimeValueTests, DefaultsToZero)
{
    const TimeValue value;

    EXPECT_EQ(value.ticks(), std::int64_t{0});
    EXPECT_TRUE(value.isZero());
    EXPECT_FALSE(value.isPositive());
    EXPECT_FALSE(value.isNegative());
}

TEST(TimeValueTests, PreservesExactTickValue)
{
    const TimeValue value = TimeValue::fromTicks(12345);

    EXPECT_EQ(value.ticks(), std::int64_t{12345});
    EXPECT_TRUE(value.isPositive());
}

TEST(TimeValueTests, ConvertsWholeSecondsAndMillisecondsExactly)
{
    const auto seconds = TimeValue::fromSeconds(2);
    const auto milliseconds = TimeValue::fromMilliseconds(3);

    ASSERT_TRUE(seconds);
    ASSERT_TRUE(milliseconds);

    EXPECT_EQ(seconds.value().ticks(), 2 * kTimeTicksPerSecond);
    EXPECT_EQ(milliseconds.value().ticks(), 3 * kTimeTicksPerMillisecond);
}

TEST(TimeValueTests, RejectsConversionsThatOverflow)
{
    const auto tooManySeconds =
        TimeValue::fromSeconds(std::numeric_limits<std::int64_t>::max());
    const auto tooFewSeconds =
        TimeValue::fromSeconds(std::numeric_limits<std::int64_t>::min());
    const auto tooManyMilliseconds =
        TimeValue::fromMilliseconds(std::numeric_limits<std::int64_t>::max());

    ASSERT_FALSE(tooManySeconds);
    EXPECT_EQ(tooManySeconds.error().code(), ErrorCode::InvalidArgument);

    ASSERT_FALSE(tooFewSeconds);
    EXPECT_EQ(tooFewSeconds.error().code(), ErrorCode::InvalidArgument);

    ASSERT_FALSE(tooManyMilliseconds);
    EXPECT_EQ(tooManyMilliseconds.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimeValueTests, AddsAndSubtracts)
{
    const TimeValue ten = TimeValue::fromTicks(10);
    const TimeValue four = TimeValue::fromTicks(4);

    EXPECT_EQ((ten + four).ticks(), std::int64_t{14});
    EXPECT_EQ((ten - four).ticks(), std::int64_t{6});
}

TEST(TimeValueTests, SupportsNegativeValues)
{
    const TimeValue negative = TimeValue::fromTicks(-25);
    const TimeValue positive = TimeValue::fromTicks(10);

    EXPECT_TRUE(negative.isNegative());
    EXPECT_FALSE(negative.isPositive());
    EXPECT_EQ((negative + positive).ticks(), std::int64_t{-15});
    EXPECT_EQ((negative - positive).ticks(), std::int64_t{-35});
}

TEST(TimeValueTests, ComparesValues)
{
    const TimeValue earlier = TimeValue::fromTicks(-5);
    const TimeValue zero;
    const TimeValue later = TimeValue::fromTicks(5);

    EXPECT_LT(earlier, zero);
    EXPECT_LT(zero, later);
    EXPECT_EQ(zero, TimeValue{});
    EXPECT_NE(earlier, later);
}

TEST(TimeValueTests, SaturatesOnOverflow)
{
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

    const TimeValue maximum = TimeValue::fromTicks(kMax);
    const TimeValue minimum = TimeValue::fromTicks(kMin);
    const TimeValue one = TimeValue::fromTicks(1);

    EXPECT_EQ((maximum + one).ticks(), kMax);
    EXPECT_EQ((minimum - one).ticks(), kMin);
    EXPECT_EQ((maximum - minimum).ticks(), kMax);
    EXPECT_EQ((minimum - maximum).ticks(), kMin);
    EXPECT_EQ((-minimum).ticks(), kMax);
}

TEST(TimeValueTests, HandlesExtremeValuesWithoutOverflow)
{
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

    const TimeValue maximum = TimeValue::fromTicks(kMax);
    const TimeValue minimum = TimeValue::fromTicks(kMin);

    EXPECT_EQ((maximum + maximum).ticks(), kMax);
    EXPECT_EQ((minimum + minimum).ticks(), kMin);
    EXPECT_EQ((minimum - minimum).ticks(), std::int64_t{0});
    EXPECT_EQ((maximum - maximum).ticks(), std::int64_t{0});
}

TEST(TimeValueTests, CompoundAssignmentUsesSaturatingArithmetic)
{
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();

    TimeValue value = TimeValue::fromTicks(kMax);
    value += TimeValue::fromTicks(1);
    EXPECT_EQ(value.ticks(), kMax);

    value = TimeValue::fromTicks(10);
    value -= TimeValue::fromTicks(3);
    EXPECT_EQ(value.ticks(), std::int64_t{7});
}

} // namespace
