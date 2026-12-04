#include "keymist/core/types/Rational.h"

#include "keymist/core/errors/Error.h"

#include <limits>
#include <numeric>
#include <string>
#include <utility>

namespace keymist::core::types
{

namespace
{

core::errors::Error invalidRational(std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   "Invalid rational value")
        .withModule("core.types")
        .withDetail(std::move(detail));
}

} // namespace

core::errors::Result<Rational>
Rational::fromFraction(std::int32_t numerator, std::int32_t denominator)
{
    if (denominator == 0)
    {
        return core::errors::Result<Rational>::failure(
            invalidRational("denominator must not be zero"));
    }

    std::int64_t reducedNumerator = numerator;
    std::int64_t reducedDenominator = denominator;

    if (reducedDenominator < 0)
    {
        reducedNumerator = -reducedNumerator;
        reducedDenominator = -reducedDenominator;
    }

    const std::int64_t divisor =
        std::gcd(reducedNumerator < 0 ? -reducedNumerator : reducedNumerator,
                 reducedDenominator);

    reducedNumerator /= divisor;
    reducedDenominator /= divisor;

    constexpr std::int32_t kMin = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kMax = std::numeric_limits<std::int32_t>::max();

    if (reducedNumerator < kMin || reducedNumerator > kMax ||
        reducedDenominator > kMax)
    {
        return core::errors::Result<Rational>::failure(invalidRational(
            "normalized value is outside the 32-bit component range"));
    }

    return core::errors::Result<Rational>::success(
        Rational(static_cast<std::int32_t>(reducedNumerator),
                 static_cast<std::int32_t>(reducedDenominator)));
}

} // namespace keymist::core::types
