#pragma once

#include "keymist/core/errors/Result.h"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace keymist::core::types
{

namespace detail
{

struct ProjectIdTag final
{
};

struct MediaIdTag final
{
};

struct TrackIdTag final
{
};

struct ClipIdTag final
{
};

struct EffectIdTag final
{
};

// Process-local generator shared by every identifier type. The definition lives
// in Ids.cpp so headers do not pull in <atomic> or <random>.
[[nodiscard]] std::uint64_t nextIdValue() noexcept;

} // namespace detail

// A type-safe 64-bit identifier. The Tag parameter makes identifiers for
// different object kinds distinct types, so they cannot be compared, assigned,
// or passed interchangeably by accident.
//
// Value 0 is the invalid/default state. Use fromValue() for external input and
// generate() for new in-process identifiers. Construction from a raw integer is
// private, which prevents accidental implicit conversions.
template <typename Tag> class StrongId final
{
public:
    constexpr StrongId() noexcept = default;

    // Rejects the reserved invalid value 0.
    [[nodiscard]] static core::errors::Result<StrongId>
    fromValue(std::uint64_t value)
    {
        if (value == 0)
        {
            return core::errors::Result<StrongId>::failure(
                core::errors::makeError(
                    core::errors::ErrorCode::InvalidArgument,
                    "Identifier value must be non-zero")
                    .withModule("core.types"));
        }

        return core::errors::Result<StrongId>::success(StrongId(value));
    }

    // Returns a new valid identifier. Values are unique within this process
    // until the 64-bit counter wraps; cross-process uniqueness is not
    // guaranteed. See docs/architecture/CORE_TYPES.md for the full contract.
    [[nodiscard]] static StrongId generate() noexcept
    {
        return StrongId(detail::nextIdValue());
    }

    [[nodiscard]] constexpr std::uint64_t value() const noexcept
    {
        return value_;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return value_ != 0;
    }

    friend constexpr bool operator==(const StrongId &lhs,
                                     const StrongId &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const StrongId &lhs, const StrongId &rhs) noexcept = default;

private:
    explicit constexpr StrongId(std::uint64_t value) noexcept : value_(value)
    {
    }

    std::uint64_t value_ = 0;
};

using ProjectId = StrongId<detail::ProjectIdTag>;
using MediaId = StrongId<detail::MediaIdTag>;
using TrackId = StrongId<detail::TrackIdTag>;
using ClipId = StrongId<detail::ClipIdTag>;
using EffectId = StrongId<detail::EffectIdTag>;

} // namespace keymist::core::types

namespace std
{

template <typename Tag>
struct hash<keymist::core::types::StrongId<Tag>>
{
    [[nodiscard]] std::size_t
    operator()(const keymist::core::types::StrongId<Tag> &id) const noexcept
    {
        return std::hash<std::uint64_t>{}(id.value());
    }
};

} // namespace std
