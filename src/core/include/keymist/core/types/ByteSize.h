#pragma once

#include <compare>
#include <cstdint>

namespace keymist::core::types
{

// A distinct byte count. Wrapping the integer prevents byte sizes from being
// mixed with item counts, frame counts, or other integer quantities.
//
// The stored value is exact and unsigned. The binary-unit conversions exist
// for display and logging only; exact size arithmetic uses bytes().
class ByteSize final
{
public:
    constexpr ByteSize() noexcept = default;

    [[nodiscard]] static constexpr ByteSize
    fromBytes(std::uint64_t bytes) noexcept
    {
        return ByteSize(bytes);
    }

    [[nodiscard]] constexpr std::uint64_t bytes() const noexcept
    {
        return bytes_;
    }

    [[nodiscard]] constexpr bool isZero() const noexcept
    {
        return bytes_ == 0;
    }

    [[nodiscard]] constexpr double kibibytes() const noexcept
    {
        return static_cast<double>(bytes_) / 1024.0;
    }

    [[nodiscard]] constexpr double mebibytes() const noexcept
    {
        return static_cast<double>(bytes_) / (1024.0 * 1024.0);
    }

    [[nodiscard]] constexpr double gibibytes() const noexcept
    {
        return static_cast<double>(bytes_) / (1024.0 * 1024.0 * 1024.0);
    }

    friend constexpr bool operator==(const ByteSize &lhs,
                                     const ByteSize &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const ByteSize &lhs, const ByteSize &rhs) noexcept = default;

private:
    explicit constexpr ByteSize(std::uint64_t bytes) noexcept : bytes_(bytes)
    {
    }

    std::uint64_t bytes_ = 0;
};

} // namespace keymist::core::types
