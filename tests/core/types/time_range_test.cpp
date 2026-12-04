#include "keymist/core/types/TimeRange.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::TimeRange;
using keymist::core::types::TimeValue;

TimeValue ticks(std::int64_t value)
{
    return TimeValue::fromTicks(value);
}

TEST(TimeRangeTests, DefaultsToEmptyAtZero)
{
    const TimeRange range;

    EXPECT_TRUE(range.isEmpty());
    EXPECT_EQ(range.start(), TimeValue{});
    EXPECT_EQ(range.end(), TimeValue{});
    EXPECT_EQ(range.duration(), TimeValue{});
}

TEST(TimeRangeTests, ConstructsNormalRange)
{
    const auto range = TimeRange::fromBounds(ticks(10), ticks(20));

    ASSERT_TRUE(range);
    EXPECT_EQ(range.value().start(), ticks(10));
    EXPECT_EQ(range.value().end(), ticks(20));
    EXPECT_EQ(range.value().duration(), ticks(10));
    EXPECT_FALSE(range.value().isEmpty());
}

TEST(TimeRangeTests, EmptyRangeHasZeroDuration)
{
    const auto range = TimeRange::fromBounds(ticks(10), ticks(10));

    ASSERT_TRUE(range);
    EXPECT_TRUE(range.value().isEmpty());
    EXPECT_EQ(range.value().duration(), TimeValue{});
}

TEST(TimeRangeTests, RejectsEndBeforeStart)
{
    const auto range = TimeRange::fromBounds(ticks(20), ticks(10));

    ASSERT_FALSE(range);
    EXPECT_EQ(range.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimeRangeTests, ConstructsFromStartAndDuration)
{
    const auto range = TimeRange::fromStartAndDuration(ticks(10), ticks(5));

    ASSERT_TRUE(range);
    EXPECT_EQ(range.value().start(), ticks(10));
    EXPECT_EQ(range.value().end(), ticks(15));
    EXPECT_EQ(range.value().duration(), ticks(5));
}

TEST(TimeRangeTests, RejectsNegativeDuration)
{
    const auto range = TimeRange::fromStartAndDuration(ticks(10), ticks(-1));

    ASSERT_FALSE(range);
    EXPECT_EQ(range.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimeRangeTests, RejectsEndOverflow)
{
    const auto range = TimeRange::fromStartAndDuration(
        TimeValue::fromTicks(std::numeric_limits<std::int64_t>::max()),
        ticks(1));

    ASSERT_FALSE(range);
    EXPECT_EQ(range.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimeRangeTests, UsesHalfOpenContainment)
{
    const auto range = TimeRange::fromBounds(ticks(10), ticks(20));
    ASSERT_TRUE(range);

    EXPECT_TRUE(range.value().contains(ticks(10)));
    EXPECT_TRUE(range.value().contains(ticks(19)));
    EXPECT_FALSE(range.value().contains(ticks(20)));
    EXPECT_FALSE(range.value().contains(ticks(9)));
}

TEST(TimeRangeTests, EmptyRangeContainsNoInstants)
{
    const auto range = TimeRange::fromBounds(ticks(10), ticks(10));
    ASSERT_TRUE(range);

    EXPECT_FALSE(range.value().contains(ticks(10)));
    EXPECT_FALSE(range.value().contains(ticks(9)));
    EXPECT_FALSE(range.value().contains(ticks(11)));
}

TEST(TimeRangeTests, ContainsInnerRange)
{
    const auto outer = TimeRange::fromBounds(ticks(0), ticks(100));
    const auto inner = TimeRange::fromBounds(ticks(10), ticks(20));
    const auto same = TimeRange::fromBounds(ticks(0), ticks(100));
    const auto crossing = TimeRange::fromBounds(ticks(50), ticks(101));
    const auto emptyInside = TimeRange::fromBounds(ticks(50), ticks(50));
    const auto emptyOutside = TimeRange::fromBounds(ticks(200), ticks(200));
    const auto emptyAtStart = TimeRange::fromBounds(ticks(0), ticks(0));
    const auto emptyAtEnd = TimeRange::fromBounds(ticks(100), ticks(100));
    const auto emptyBefore = TimeRange::fromBounds(ticks(-1), ticks(-1));
    const auto emptyOuter = TimeRange::fromBounds(ticks(50), ticks(50));

    ASSERT_TRUE(outer);
    ASSERT_TRUE(inner);
    ASSERT_TRUE(same);
    ASSERT_TRUE(crossing);
    ASSERT_TRUE(emptyInside);
    ASSERT_TRUE(emptyOutside);
    ASSERT_TRUE(emptyAtStart);
    ASSERT_TRUE(emptyAtEnd);
    ASSERT_TRUE(emptyBefore);
    ASSERT_TRUE(emptyOuter);

    EXPECT_TRUE(outer.value().contains(inner.value()));
    EXPECT_TRUE(outer.value().contains(same.value()));
    EXPECT_FALSE(outer.value().contains(crossing.value()));
    EXPECT_TRUE(outer.value().contains(emptyInside.value()));
    EXPECT_FALSE(outer.value().contains(emptyOutside.value()));
    EXPECT_TRUE(outer.value().contains(emptyAtStart.value()));
    EXPECT_FALSE(outer.value().contains(emptyAtEnd.value()));
    EXPECT_FALSE(outer.value().contains(emptyBefore.value()));
    EXPECT_FALSE(emptyOuter.value().contains(emptyInside.value()));
}

TEST(TimeRangeTests, DetectsOverlapWithHalfOpenBoundaries)
{
    const auto first = TimeRange::fromBounds(ticks(0), ticks(10));
    const auto adjacent = TimeRange::fromBounds(ticks(10), ticks(20));
    const auto overlapping = TimeRange::fromBounds(ticks(5), ticks(15));
    const auto empty = TimeRange::fromBounds(ticks(5), ticks(5));

    ASSERT_TRUE(first);
    ASSERT_TRUE(adjacent);
    ASSERT_TRUE(overlapping);
    ASSERT_TRUE(empty);

    EXPECT_FALSE(first.value().overlaps(adjacent.value()));
    EXPECT_TRUE(first.value().overlaps(overlapping.value()));
    EXPECT_FALSE(first.value().overlaps(empty.value()));
    EXPECT_FALSE(empty.value().overlaps(first.value()));
}

TEST(TimeRangeTests, DurationSaturatesForExtremeRanges)
{
    const auto range = TimeRange::fromBounds(
        TimeValue::fromTicks(std::numeric_limits<std::int64_t>::min()),
        TimeValue::fromTicks(std::numeric_limits<std::int64_t>::max()));

    ASSERT_TRUE(range);
    EXPECT_EQ(range.value().duration().ticks(),
              std::numeric_limits<std::int64_t>::max());
}

} // namespace
