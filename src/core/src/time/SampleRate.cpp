#include "keymist/core/time/SampleRate.h"

#include "keymist/core/errors/Error.h"

#include <string>
#include <utility>

namespace keymist::core::time
{

namespace
{

core::errors::Error invalidSampleRate(std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   core::errors::ErrorCategory::Core,
                                   "Invalid sample rate")
        .withModule("core.time")
        .withDetail(std::move(detail));
}

} // namespace

core::errors::Result<SampleRate>
SampleRate::fromHertz(std::int32_t hertz)
{
    if (hertz <= 0)
    {
        return core::errors::Result<SampleRate>::failure(
            invalidSampleRate("sample rate must be positive"));
    }

    return core::errors::Result<SampleRate>::success(SampleRate(hertz));
}

SampleRate SampleRate::hz44100()
{
    return SampleRate(44100);
}

SampleRate SampleRate::hz48000()
{
    return SampleRate(48000);
}

SampleRate SampleRate::hz88200()
{
    return SampleRate(88200);
}

SampleRate SampleRate::hz96000()
{
    return SampleRate(96000);
}

core::errors::Result<Timebase> SampleRate::sampleDuration() const
{
    if (!isValid())
    {
        return core::errors::Result<Timebase>::failure(
            invalidSampleRate("sample rate must be positive"));
    }

    const auto duration = types::Rational::fromFraction(1, hertz_);

    if (!duration)
    {
        return core::errors::Result<Timebase>::failure(
            invalidSampleRate("sample duration cannot be represented"));
    }

    return Timebase::fromSecondsPerTick(duration.value());
}

} // namespace keymist::core::time
