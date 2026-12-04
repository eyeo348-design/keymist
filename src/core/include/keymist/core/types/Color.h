#pragma once

#include <cstdint>

namespace keymist::core::types
{

namespace detail
{

constexpr int clampColorChannel(int value) noexcept
{
    if (value < 0)
    {
        return 0;
    }

    if (value > 255)
    {
        return 255;
    }

    return value;
}

} // namespace detail

// An 8-bit RGBA color. Components are stored as unsigned bytes in the range
// 0-255. fromRgba() clamps out-of-range integer input, so every Color value is
// representable and valid. The default is opaque black.
//
// This type deliberately has no color-space, gamma, or conversion behavior.
// Those belong to a future color-management layer.
class Color final
{
public:
    constexpr Color() noexcept = default;

    [[nodiscard]] static constexpr Color
    fromRgba(int red, int green, int blue, int alpha = 255) noexcept
    {
        return Color(
            static_cast<std::uint8_t>(detail::clampColorChannel(red)),
            static_cast<std::uint8_t>(detail::clampColorChannel(green)),
            static_cast<std::uint8_t>(detail::clampColorChannel(blue)),
            static_cast<std::uint8_t>(detail::clampColorChannel(alpha)));
    }

    [[nodiscard]] constexpr std::uint8_t red() const noexcept
    {
        return red_;
    }

    [[nodiscard]] constexpr std::uint8_t green() const noexcept
    {
        return green_;
    }

    [[nodiscard]] constexpr std::uint8_t blue() const noexcept
    {
        return blue_;
    }

    [[nodiscard]] constexpr std::uint8_t alpha() const noexcept
    {
        return alpha_;
    }

    friend constexpr bool operator==(const Color &lhs,
                                     const Color &rhs) noexcept = default;

private:
    constexpr Color(std::uint8_t red, std::uint8_t green, std::uint8_t blue,
                    std::uint8_t alpha) noexcept
        : red_(red), green_(green), blue_(blue), alpha_(alpha)
    {
    }

    std::uint8_t red_ = 0;
    std::uint8_t green_ = 0;
    std::uint8_t blue_ = 0;
    std::uint8_t alpha_ = 255;
};

} // namespace keymist::core::types
