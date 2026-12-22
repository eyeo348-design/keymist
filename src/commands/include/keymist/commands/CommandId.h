#pragma once

#include "keymist/core/errors/Result.h"

#include <compare>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace keymist::commands
{

// Maximum accepted command identifier length in UTF-8 bytes.
inline constexpr std::size_t kMaxCommandIdLength = 128;

// A stable, strongly typed command identifier.
//
// Command identifiers are lowercase, dot-separated segments such as
// "application.settings.open". They are part of the command metadata and are
// used for registration, lookup, shortcuts, and settings persistence. They are
// deliberately not UUIDs and are never translated for display: the user-visible
// name lives in CommandMetadata.
//
// The type has no implicit conversion to or from a string. Use parse() to
// validate an identifier before it enters the registry. The default value is
// not permitted; every CommandId is valid.
class CommandId final
{
public:
    [[nodiscard]] static core::errors::Result<CommandId>
    parse(std::string_view text);

    [[nodiscard]] std::string_view value() const noexcept
    {
        return value_;
    }

    friend bool operator==(const CommandId &lhs,
                           const CommandId &rhs) noexcept = default;

    friend std::strong_ordering
    operator<=>(const CommandId &lhs, const CommandId &rhs) noexcept = default;

private:
    explicit CommandId(std::string value) noexcept;

    std::string value_;
};

} // namespace keymist::commands

namespace std
{

template <> struct hash<keymist::commands::CommandId>
{
    [[nodiscard]] std::size_t
    operator()(const keymist::commands::CommandId &id) const noexcept
    {
        return std::hash<std::string_view>{}(id.value());
    }
};

} // namespace std
