#include "keymist/core/time/Timebase.h"

#include "keymist/core/errors/Error.h"
#include "keymist/core/types/TimeValue.h"

#include <limits>
#include <string>
#include <utility>

namespace keymist::core::time
{

namespace
{

core::errors::Error invalidTimebase(std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   core::errors::ErrorCategory::Core,
                                   "Invalid timebase")
        .withModule("core.time")
        .withDetail(std::move(detail));
}

core::errors::Error invalidTimestamp(std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   core::errors::ErrorCategory::Core,
                                   "Invalid timestamp")
        .withModule("core.time")
        .withDetail(std::move(detail));
}

core::errors::Error timestampOverflow(std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   core::errors::ErrorCategory::Core,
                                   "Timestamp arithmetic overflowed")
        .withModule("core.time")
        .withDetail(std::move(detail));
}

} // namespace

core::errors::Result<Timebase>
Timebase::fromSecondsPerTick(types::Rational secondsPerTick)
{
    if (!secondsPerTick.isPositive())
    {
        return core::errors::Result<Timebase>::failure(
            invalidTimebase("seconds per tick must be positive"));
    }

    return core::errors::Result<Timebase>::success(
        Timebase(secondsPerTick));
}

core::errors::Result<Timebase>
Timebase::fromTicksPerSecond(std::int32_t ticksPerSecond)
{
    if (ticksPerSecond <= 0)
    {
        return core::errors::Result<Timebase>::failure(
            invalidTimebase("ticks per second must be positive"));
    }

    const auto secondsPerTick =
        types::Rational::fromFraction(1, ticksPerSecond);

    if (!secondsPerTick)
    {
        return core::errors::Result<Timebase>::failure(
            invalidTimebase("ticks per second cannot be represented"));
    }

    return core::errors::Result<Timebase>::success(
        Timebase(secondsPerTick.value()));
}

Timebase Timebase::project()
{
    return Timebase(types::Rational::fromFraction(
                        1, static_cast<std::int32_t>(types::kTimeTicksPerSecond))
                        .value());
}

Timebase Timebase::seconds()
{
    return Timebase(types::Rational::fromInteger(1));
}

Timebase Timebase::milliseconds()
{
    return Timebase(types::Rational::fromFraction(1, 1000).value());
}

core::errors::Result<Timestamp>
Timestamp::fromTicks(std::int64_t ticks, Timebase timebase)
{
    if (!timebase.isValid())
    {
        return core::errors::Result<Timestamp>::failure(
            invalidTimestamp("timebase must be valid"));
    }

    return core::errors::Result<Timestamp>::success(
        Timestamp(ticks, timebase));
}

core::errors::Result<Timestamp> Timestamp::zero(Timebase timebase)
{
    return fromTicks(0, timebase);
}

core::errors::Result<Timestamp>
Timestamp::offsetByTicks(std::int64_t deltaTicks) const
{
    if (!isValid())
    {
        return core::errors::Result<Timestamp>::failure(
            invalidTimestamp("timestamp has no valid timebase"));
    }

    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

    if ((deltaTicks > 0 && ticks_ > kMax - deltaTicks) ||
        (deltaTicks < 0 && ticks_ < kMin - deltaTicks))
    {
        return core::errors::Result<Timestamp>::failure(
            timestampOverflow("tick offset is outside the 64-bit range"));
    }

    return core::errors::Result<Timestamp>::success(
        Timestamp(ticks_ + deltaTicks, timebase_));
}

core::errors::Result<std::int64_t>
Timestamp::differenceInTicks(const Timestamp &other) const
{
    if (!isValid() || !other.isValid())
    {
        return core::errors::Result<std::int64_t>::failure(
            invalidTimestamp("both timestamps must have a valid timebase"));
    }

    if (timebase_ != other.timebase_)
    {
        return core::errors::Result<std::int64_t>::failure(
            invalidTimestamp("timestamps use different timebases"));
    }

    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

    if ((other.ticks_ > 0 && ticks_ < kMin + other.ticks_) ||
        (other.ticks_ < 0 && ticks_ > kMax + other.ticks_))
    {
        return core::errors::Result<std::int64_t>::failure(
            timestampOverflow("tick difference is outside the 64-bit range"));
    }

    return core::errors::Result<std::int64_t>::success(ticks_ - other.ticks_);
}

core::errors::Result<std::strong_ordering>
Timestamp::compare(const Timestamp &other) const
{
    if (!isValid() || !other.isValid())
    {
        return core::errors::Result<std::strong_ordering>::failure(
            invalidTimestamp("both timestamps must have a valid timebase"));
    }

    if (timebase_ != other.timebase_)
    {
        return core::errors::Result<std::strong_ordering>::failure(
            invalidTimestamp(
                "timestamps use different timebases; convert explicitly"));
    }

    return core::errors::Result<std::strong_ordering>::success(
        ticks_ <=> other.ticks_);
}

} // namespace keymist::core::time
