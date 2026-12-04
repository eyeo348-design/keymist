#include "keymist/core/types/TimeValue.h"

#include "keymist/core/errors/Error.h"

#include <limits>
#include <string>

namespace keymist::core::types
{

namespace
{

core::errors::Result<std::int64_t> checkedMultiply(std::int64_t value,
                                                   std::int64_t scale)
{
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

    // scale is a positive compile-time constant.
    if (value > kMax / scale || value < kMin / scale)
    {
        return core::errors::Result<std::int64_t>::failure(
            core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                    "Time value is out of range")
                .withModule("core.types")
                .withDetail(std::to_string(value) + " scaled by " +
                            std::to_string(scale)));
    }

    return core::errors::Result<std::int64_t>::success(value * scale);
}

} // namespace

core::errors::Result<TimeValue>
TimeValue::fromSeconds(std::int64_t seconds)
{
    const auto ticks = checkedMultiply(seconds, kTimeTicksPerSecond);

    if (!ticks)
    {
        return core::errors::Result<TimeValue>::failure(ticks.error());
    }

    return core::errors::Result<TimeValue>::success(
        TimeValue::fromTicks(ticks.value()));
}

core::errors::Result<TimeValue>
TimeValue::fromMilliseconds(std::int64_t milliseconds)
{
    const auto ticks = checkedMultiply(milliseconds, kTimeTicksPerMillisecond);

    if (!ticks)
    {
        return core::errors::Result<TimeValue>::failure(ticks.error());
    }

    return core::errors::Result<TimeValue>::success(
        TimeValue::fromTicks(ticks.value()));
}

} // namespace keymist::core::types
