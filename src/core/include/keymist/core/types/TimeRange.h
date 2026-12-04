#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/TimeValue.h"

namespace keymist::core::types
{

// A half-open time interval [start, end). The end instant is not included, so
// adjacent ranges [0, 10) and [10, 20) do not overlap and share no instants.
//
// A TimeRange is always valid because fromBounds() rejects end < start. An
// empty range has start == end and contains no instants. Duration is end-start
// and saturates at the 64-bit maximum for extreme ranges.
class TimeRange final
{
public:
    // Empty range at time zero.
    constexpr TimeRange() noexcept = default;

    // Rejects a range whose end precedes its start.
    [[nodiscard]] static core::errors::Result<TimeRange>
    fromBounds(TimeValue start, TimeValue end);

    // Rejects a negative duration or an end that would overflow.
    [[nodiscard]] static core::errors::Result<TimeRange>
    fromStartAndDuration(TimeValue start, TimeValue duration);

    [[nodiscard]] constexpr TimeValue start() const noexcept
    {
        return start_;
    }

    [[nodiscard]] constexpr TimeValue end() const noexcept
    {
        return end_;
    }

    // Non-negative for every valid range. Saturates for extreme spans.
    [[nodiscard]] constexpr TimeValue duration() const noexcept
    {
        return end_ - start_;
    }

    [[nodiscard]] constexpr bool isEmpty() const noexcept
    {
        return start_ == end_;
    }

    // Half-open containment: start is included, end is excluded. Empty ranges
    // contain no instants.
    [[nodiscard]] constexpr bool contains(TimeValue value) const noexcept
    {
        return !isEmpty() && value >= start_ && value < end_;
    }

    // Set containment. A non-empty other range must fit inside this range. An
    // empty other range is contained only when its position is contained by
    // this range, so an empty range at the outer end boundary is not contained.
    [[nodiscard]] constexpr bool contains(const TimeRange &other) const noexcept
    {
        if (other.isEmpty())
        {
            return contains(other.start_);
        }

        return other.start_ >= start_ && other.end_ <= end_;
    }

    // Half-open overlap. Empty ranges never overlap anything.
    [[nodiscard]] constexpr bool overlaps(const TimeRange &other) const noexcept
    {
        return !isEmpty() && !other.isEmpty() && start_ < other.end_ &&
               other.start_ < end_;
    }

    friend constexpr bool operator==(const TimeRange &lhs,
                                     const TimeRange &rhs) noexcept = default;

private:
    constexpr TimeRange(TimeValue start, TimeValue end) noexcept
        : start_(start), end_(end)
    {
    }

    TimeValue start_{};
    TimeValue end_{};
};

} // namespace keymist::core::types
