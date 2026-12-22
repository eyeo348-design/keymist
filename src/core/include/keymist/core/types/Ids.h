#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/uuid/Uuid.h"

#include <compare>
#include <cstddef>
#include <functional>
#include <string>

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

struct MediaSourceIdTag final
{
};

struct TrackIdTag final
{
};

struct ClipIdTag final
{
};

struct MarkerIdTag final
{
};

struct LinkGroupIdTag final
{
};

struct EffectIdTag final
{
};

struct KeyframeIdTag final
{
};

struct SequenceIdTag final
{
};

struct MediaBinIdTag final
{
};

struct VideoPresetIdTag final
{
};

} // namespace detail

// A type-safe identifier wrapping one RFC 9562 UUID. The Tag parameter makes
// identifiers for different object kinds distinct types, so they cannot be
// compared, assigned, or passed interchangeably by accident.
//
// The default value is the Nil UUID, which is reserved as the invalid state and
// is never produced by generate(). fromUuid() rejects Nil. The exact 16-byte
// UUID value is preserved through copy, move, persistence, and reload.
//
// Generation is separate from representation: copying or deserializing an
// identifier never creates a new value. Call generate() only when the
// application is creating a genuinely new object.
template <typename Tag> class StrongId final
{
public:
    constexpr StrongId() noexcept = default;

    // Rejects the Nil UUID.
    [[nodiscard]] static core::errors::Result<StrongId>
    fromUuid(uuid::Uuid value);

    // Generates a new UUIDv7 through the central UUID generator. Returns an
    // error if the secure random source or system clock fails; it never falls
    // back to a Nil or predictable value.
    [[nodiscard]] static core::errors::Result<StrongId> generate();

    [[nodiscard]] constexpr const uuid::Uuid &uuid() const noexcept
    {
        return value_;
    }

    [[nodiscard]] std::string toString() const
    {
        return value_.toString();
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return !value_.isNil();
    }

    friend constexpr bool operator==(const StrongId &lhs,
                                     const StrongId &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const StrongId &lhs, const StrongId &rhs) noexcept = default;

private:
    explicit constexpr StrongId(const uuid::Uuid &value) noexcept : value_(value)
    {
    }

    uuid::Uuid value_{};
};

using ProjectId = StrongId<detail::ProjectIdTag>;
using MediaId = StrongId<detail::MediaIdTag>;
using MediaSourceId = StrongId<detail::MediaSourceIdTag>;
using TrackId = StrongId<detail::TrackIdTag>;
using ClipId = StrongId<detail::ClipIdTag>;
using MarkerId = StrongId<detail::MarkerIdTag>;
using LinkGroupId = StrongId<detail::LinkGroupIdTag>;
using EffectId = StrongId<detail::EffectIdTag>;
using KeyframeId = StrongId<detail::KeyframeIdTag>;
using SequenceId = StrongId<detail::SequenceIdTag>;
using MediaBinId = StrongId<detail::MediaBinIdTag>;
using VideoPresetId = StrongId<detail::VideoPresetIdTag>;

} // namespace keymist::core::types

namespace std
{

template <typename Tag>
struct hash<keymist::core::types::StrongId<Tag>>
{
    [[nodiscard]] std::size_t
    operator()(const keymist::core::types::StrongId<Tag> &id) const noexcept
    {
        return std::hash<keymist::core::uuid::Uuid>{}(id.uuid());
    }
};

} // namespace std
