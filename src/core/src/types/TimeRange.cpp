#include "keymist/core/types/TimeRange.h"

#include "keymist/core/errors/Error.h"

#include <limits>
#include <string>
#include <utility>

namespace keymist::core::types
{

namespace
{

core::errors::Error invalidRange(std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   "Invalid time range")
        .withModule("core.types")
        .withDetail(std::move(detail));
}

} // namespace

core::errors::Result<TimeRange>
TimeRange::fromBounds(TimeValue start, TimeValue end)
{
    if (end < start)
    {
        return core::errors::Result<TimeRange>::failure(
            invalidRange("end must not precede start"));
    }

    return core::errors::Result<TimeRange>::success(TimeRange(start, end));
}

core::errors::Result<TimeRange>
TimeRange::fromStartAndDuration(TimeValue start, TimeValue duration)
{
    if (duration.isNegative())
    {
        return core::errors::Result<TimeRange>::failure(
            invalidRange("duration must not be negative"));
    }

    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();

    if (duration.ticks() > 0 && start.ticks() > kMax - duration.ticks())
    {
        return core::errors::Result<TimeRange>::failure(
            invalidRange("end would overflow the time value range"));
    }

    return fromBounds(start,
                      TimeValue::fromTicks(start.ticks() + duration.ticks()));
}

} // namespace keymist::core::types
