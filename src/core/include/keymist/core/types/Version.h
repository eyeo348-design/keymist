#pragma once

#include "keymist/core/errors/Result.h"

#include <compare>
#include <cstdint>
#include <string>
#include <string_view>

namespace keymist::core::types
{

// A three-component version number: major.minor.patch.
//
// Version is deliberately not a full semantic-version implementation. It has
// no pre-release or build-metadata components and applies no ordering rules
// beyond comparing the numeric components. It exists for application,
// project-format, and file-format versions that need exact, comparable
// components.
class Version final
{
public:
    constexpr Version() noexcept = default;

    constexpr Version(std::uint32_t major, std::uint32_t minor,
                      std::uint32_t patch) noexcept
        : major_(major), minor_(minor), patch_(patch)
    {
    }

    // Parses the canonical "major.minor.patch" form. Each component must be a
    // decimal unsigned 32-bit integer with no sign, whitespace, or leading
    // zeros (except the single digit "0"). Exactly three components are
    // required. Returns InvalidArgument for any other input, including
    // overflow.
    [[nodiscard]] static core::errors::Result<Version>
    parse(std::string_view text);

    [[nodiscard]] constexpr std::uint32_t major() const noexcept
    {
        return major_;
    }

    [[nodiscard]] constexpr std::uint32_t minor() const noexcept
    {
        return minor_;
    }

    [[nodiscard]] constexpr std::uint32_t patch() const noexcept
    {
        return patch_;
    }

    // Returns the canonical "major.minor.patch" form.
    [[nodiscard]] std::string toString() const;

    friend constexpr bool operator==(const Version &lhs,
                                     const Version &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const Version &lhs, const Version &rhs) noexcept = default;

private:
    std::uint32_t major_ = 0;
    std::uint32_t minor_ = 0;
    std::uint32_t patch_ = 0;
};

} // namespace keymist::core::types
