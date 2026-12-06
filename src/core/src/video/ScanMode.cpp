#include "keymist/core/video/ScanMode.h"

#include "VideoError.h"

#include <limits>
#include <numeric>

namespace keymist::core::video
{

core::errors::Result<VideoScan>
VideoScan::create(ScanMode mode, FieldOrder fieldOrder)
{
    if (!isKnownScanMode(mode))
    {
        return core::errors::Result<VideoScan>::failure(
            detail::videoError("Invalid scan mode", "scan mode is unknown"));
    }

    if (!isKnownFieldOrder(fieldOrder))
    {
        return core::errors::Result<VideoScan>::failure(
            detail::videoError("Invalid field order", "field order is unknown"));
    }

    switch (mode)
    {
    case ScanMode::Progressive:
    case ScanMode::Psf:
        if (fieldOrder != FieldOrder::NotApplicable)
        {
            return core::errors::Result<VideoScan>::failure(
                detail::videoError(
                    "Invalid scan configuration",
                    "progressive and PsF video require NotApplicable field "
                    "order"));
        }
        break;
    case ScanMode::Interlaced:
        if (fieldOrder != FieldOrder::TopFieldFirst &&
            fieldOrder != FieldOrder::BottomFieldFirst)
        {
            return core::errors::Result<VideoScan>::failure(
                detail::videoError(
                    "Invalid scan configuration",
                    "interlaced video requires top- or bottom-field-first "
                    "order"));
        }
        break;
    }

    return core::errors::Result<VideoScan>::success(
        VideoScan(mode, fieldOrder));
}

VideoScan VideoScan::progressive()
{
    return VideoScan(ScanMode::Progressive, FieldOrder::NotApplicable);
}

core::errors::Result<VideoScan>
VideoScan::interlaced(FieldOrder fieldOrder)
{
    return create(ScanMode::Interlaced, fieldOrder);
}

VideoScan VideoScan::psf()
{
    return VideoScan(ScanMode::Psf, FieldOrder::NotApplicable);
}

core::errors::Result<types::Rational>
VideoScan::fieldRate(const time::FrameRate &frameRate) const
{
    if (!isValid())
    {
        return core::errors::Result<types::Rational>::failure(
            detail::videoError("Invalid field rate", "scan configuration is invalid"));
    }

    if (!frameRate.isValid())
    {
        return core::errors::Result<types::Rational>::failure(
            detail::videoError("Invalid field rate", "frame rate is invalid"));
    }

    if (!isInterlaced())
    {
        return core::errors::Result<types::Rational>::success(
            frameRate.framesPerSecond());
    }

    const types::Rational &rate = frameRate.framesPerSecond();
    std::int64_t numerator =
        static_cast<std::int64_t>(rate.numerator()) * 2;
    std::int64_t denominator = rate.denominator();

    const std::int64_t divisor = std::gcd(numerator, denominator);
    numerator /= divisor;
    denominator /= divisor;

    constexpr std::int64_t kMax =
        std::numeric_limits<std::int32_t>::max();

    if (numerator > kMax || denominator > kMax)
    {
        return core::errors::Result<types::Rational>::failure(
            detail::videoError("Invalid field rate",
                               "interlaced field rate cannot be represented"));
    }

    const auto fieldRate = types::Rational::fromFraction(
        static_cast<std::int32_t>(numerator),
        static_cast<std::int32_t>(denominator));

    if (!fieldRate)
    {
        return core::errors::Result<types::Rational>::failure(
            detail::videoError("Invalid field rate",
                               "interlaced field rate cannot be represented"));
    }

    return core::errors::Result<types::Rational>::success(fieldRate.value());
}

} // namespace keymist::core::video
