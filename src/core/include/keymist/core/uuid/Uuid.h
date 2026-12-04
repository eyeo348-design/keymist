#pragma once

#include "keymist/core/errors/Result.h"

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace keymist::core::uuid
{

// An RFC 9562 UUID stored as exactly 16 bytes.
//
// The byte array is the canonical RFC network-order representation: the most
// significant byte of the first field is at index 0. No struct layout, union,
// or platform-dependent packing is involved, so values survive copying,
// serialization, and cross-platform exchange unchanged.
//
// The default value is the Nil UUID (all zero bytes). Nil is a valid UUID value
// but is reserved here as the invalid/default identifier state; generators
// never produce it.
class Uuid final
{
public:
    static constexpr std::size_t kByteCount = 16;
    static constexpr std::size_t kStringLength = 36;

    using Bytes = std::array<std::uint8_t, kByteCount>;

    constexpr Uuid() noexcept = default;

    // Adopts exactly 16 bytes in RFC network order. Any 16-byte sequence is a
    // representable UUID value; this does not validate version or variant.
    [[nodiscard]] static constexpr Uuid fromBytes(const Bytes &bytes) noexcept
    {
        return Uuid(bytes);
    }

    // Parses the canonical form xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx.
    //
    // Uppercase and lowercase hexadecimal digits are accepted. Braces, URN
    // prefixes, extra characters, missing or misplaced separators, non-hex
    // digits, and other lengths are rejected with ErrorCode::InvalidArgument.
    // A successful parse preserves the exact 128-bit value, including UUIDs
    // whose version or variant is not defined by RFC 9562.
    [[nodiscard]] static core::errors::Result<Uuid>
    parse(std::string_view text);

    [[nodiscard]] constexpr const Bytes &bytes() const noexcept
    {
        return bytes_;
    }

    [[nodiscard]] constexpr bool isNil() const noexcept
    {
        return bytes_ == Bytes{};
    }

    // Representation validity: true for every non-Nil 16-byte value. This does
    // not claim that the version or variant is defined by RFC 9562; inspect
    // version() and hasRfcVariant() for that.
    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return !isNil();
    }

    // True when the two most significant bits of byte 8 are 10, the RFC 9562
    // variant. This says nothing about the version field.
    [[nodiscard]] constexpr bool hasRfcVariant() const noexcept
    {
        return (bytes_[8] & 0xC0U) == 0x80U;
    }

    // The four version bits. Meaningful only when the UUID uses the RFC variant.
    [[nodiscard]] constexpr std::uint8_t version() const noexcept
    {
        return static_cast<std::uint8_t>(bytes_[6] >> 4U);
    }

    // The raw 48-bit timestamp field. This is defined for UUIDv7; for other
    // versions the same bits carry random or version-specific data, so callers
    // must check version() first.
    [[nodiscard]] constexpr std::uint64_t timestampMilliseconds() const noexcept
    {
        return (static_cast<std::uint64_t>(bytes_[0]) << 40U) |
               (static_cast<std::uint64_t>(bytes_[1]) << 32U) |
               (static_cast<std::uint64_t>(bytes_[2]) << 24U) |
               (static_cast<std::uint64_t>(bytes_[3]) << 16U) |
               (static_cast<std::uint64_t>(bytes_[4]) << 8U) |
               static_cast<std::uint64_t>(bytes_[5]);
    }

    // Returns the canonical lowercase form. Always 36 characters.
    [[nodiscard]] std::string toString() const;

    friend constexpr bool operator==(const Uuid &lhs,
                                     const Uuid &rhs) noexcept = default;

    // Lexicographic byte order. For UUIDv7 values from one generator this is
    // also generation order.
    friend constexpr std::strong_ordering
    operator<=>(const Uuid &lhs, const Uuid &rhs) noexcept = default;

private:
    explicit constexpr Uuid(const Bytes &bytes) noexcept : bytes_(bytes)
    {
    }

    Bytes bytes_{};
};

} // namespace keymist::core::uuid

namespace std
{

// Hashes the 16 bytes with a fixed 64-bit FNV-1a-style mix. The result is
// deterministic within one implementation but is not a persistent identifier
// and is not guaranteed stable across application versions or platforms.
template <> struct hash<keymist::core::uuid::Uuid>
{
    [[nodiscard]] std::size_t
    operator()(const keymist::core::uuid::Uuid &uuid) const noexcept
    {
        std::uint64_t hash = 14695981039346656037ULL;

        for (const std::uint8_t byte : uuid.bytes())
        {
            hash ^= byte;
            hash *= 1099511628211ULL;
        }

        return static_cast<std::size_t>(hash);
    }
};

} // namespace std
