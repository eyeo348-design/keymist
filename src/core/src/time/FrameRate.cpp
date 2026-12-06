#include "keymist/core/time/FrameRate.h"

#include "keymist/core/errors/Error.h"

#include <string>
#include <utility>

namespace keymist::core::time
{

namespace
{

core::errors::Error invalidFrameRate(std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   core::errors::ErrorCategory::Core,
                                   "Invalid frame rate")
        .withModule("core.time")
        .withDetail(std::move(detail));
}

} // namespace

core::errors::Result<FrameRate>
FrameRate::fromFraction(std::int32_t numerator, std::int32_t denominator)
{
    if (numerator <= 0 || denominator <= 0)
    {
        return core::errors::Result<FrameRate>::failure(
            invalidFrameRate("numerator and denominator must be positive"));
    }

    const auto rational =
        types::Rational::fromFraction(numerator, denominator);

    if (!rational)
    {
        return core::errors::Result<FrameRate>::failure(
            invalidFrameRate("frame rate cannot be represented"));
    }

    return core::errors::Result<FrameRate>::success(
        FrameRate(rational.value()));
}

FrameRate FrameRate::film23_976()
{
    return FrameRate(types::Rational::fromFraction(24000, 1001).value());
}

FrameRate FrameRate::film24()
{
    return FrameRate(types::Rational::fromInteger(24));
}

FrameRate FrameRate::pal25()
{
    return FrameRate(types::Rational::fromInteger(25));
}

FrameRate FrameRate::ntsc29_97()
{
    return FrameRate(types::Rational::fromFraction(30000, 1001).value());
}

FrameRate FrameRate::rate30()
{
    return FrameRate(types::Rational::fromInteger(30));
}

FrameRate FrameRate::rate48()
{
    return FrameRate(types::Rational::fromInteger(48));
}

FrameRate FrameRate::pal50()
{
    return FrameRate(types::Rational::fromInteger(50));
}

FrameRate FrameRate::ntsc59_94()
{
    return FrameRate(types::Rational::fromFraction(60000, 1001).value());
}

FrameRate FrameRate::rate60()
{
    return FrameRate(types::Rational::fromInteger(60));
}

FrameRate FrameRate::rate100()
{
    return FrameRate(types::Rational::fromInteger(100));
}

FrameRate FrameRate::ntsc119_88()
{
    return FrameRate(types::Rational::fromFraction(120000, 1001).value());
}

FrameRate FrameRate::rate120()
{
    return FrameRate(types::Rational::fromInteger(120));
}

core::errors::Result<Timebase> FrameRate::frameDuration() const
{
    if (!isValid())
    {
        return core::errors::Result<Timebase>::failure(
            invalidFrameRate("frame rate must be positive"));
    }

    const auto duration = types::Rational::fromFraction(
        framesPerSecond_.denominator(), framesPerSecond_.numerator());

    if (!duration)
    {
        return core::errors::Result<Timebase>::failure(
            invalidFrameRate("frame duration cannot be represented"));
    }

    return Timebase::fromSecondsPerTick(duration.value());
}

} // namespace keymist::core::time
