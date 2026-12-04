#include "keymist/core/types/Version.h"

#include "keymist/core/errors/Error.h"

#include <charconv>
#include <string>
#include <string_view>
#include <system_error>

namespace keymist::core::types
{

namespace
{

bool parseComponent(std::string_view text, std::uint32_t &value)
{
    if (text.empty())
    {
        return false;
    }

    // Reject leading zeros so that every value has exactly one representation.
    if (text.size() > 1 && text.front() == '0')
    {
        return false;
    }

    for (const char character : text)
    {
        if (character < '0' || character > '9')
        {
            return false;
        }
    }

    std::uint32_t parsed = 0;
    const auto result =
        std::from_chars(text.data(), text.data() + text.size(), parsed);

    if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
    {
        return false;
    }

    value = parsed;
    return true;
}

core::errors::Result<Version> invalidVersion()
{
    return core::errors::Result<Version>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::InvalidArgument,
            "Invalid version string")
            .withModule("core.types")
            .withDetail(
                "expected canonical major.minor.patch with unsigned 32-bit "
                "components"));
}

} // namespace

core::errors::Result<Version> Version::parse(std::string_view text)
{
    const auto firstSeparator = text.find('.');

    if (firstSeparator == std::string_view::npos)
    {
        return invalidVersion();
    }

    const auto secondSeparator = text.find('.', firstSeparator + 1);

    if (secondSeparator == std::string_view::npos)
    {
        return invalidVersion();
    }

    if (text.find('.', secondSeparator + 1) != std::string_view::npos)
    {
        return invalidVersion();
    }

    std::uint32_t major = 0;
    std::uint32_t minor = 0;
    std::uint32_t patch = 0;

    if (!parseComponent(text.substr(0, firstSeparator), major) ||
        !parseComponent(
            text.substr(firstSeparator + 1,
                        secondSeparator - firstSeparator - 1),
            minor) ||
        !parseComponent(text.substr(secondSeparator + 1), patch))
    {
        return invalidVersion();
    }

    return core::errors::Result<Version>::success(Version(major, minor, patch));
}

std::string Version::toString() const
{
    return std::to_string(major_) + "." + std::to_string(minor_) + "." +
           std::to_string(patch_);
}

} // namespace keymist::core::types
