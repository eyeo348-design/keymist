#pragma once

#include "keymist/core/errors/Result.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keymist::media::probe
{

// A small, strict JSON value used to read backend output. It is not a general
// serialization model: numbers keep their original token text so integer and
// rational metadata is never round-tripped through a double.
class JsonValue final
{
public:
    enum class Type : int
    {
        Null = 0,
        Bool,
        Number,
        String,
        Array,
        Object,
    };

    JsonValue() = default;

    [[nodiscard]] Type type() const noexcept
    {
        return type_;
    }

    [[nodiscard]] bool isNull() const noexcept
    {
        return type_ == Type::Null;
    }

    [[nodiscard]] bool isBool() const noexcept
    {
        return type_ == Type::Bool;
    }

    [[nodiscard]] bool isNumber() const noexcept
    {
        return type_ == Type::Number;
    }

    [[nodiscard]] bool isString() const noexcept
    {
        return type_ == Type::String;
    }

    [[nodiscard]] bool isArray() const noexcept
    {
        return type_ == Type::Array;
    }

    [[nodiscard]] bool isObject() const noexcept
    {
        return type_ == Type::Object;
    }

    [[nodiscard]] bool boolValue() const noexcept
    {
        return bool_;
    }

    // String contents, or the original lexical token for a number. Empty for
    // every other type.
    [[nodiscard]] const std::string &text() const noexcept
    {
        return text_;
    }

    [[nodiscard]] const std::vector<JsonValue> &elements() const noexcept
    {
        return elements_;
    }

    [[nodiscard]] const std::vector<std::pair<std::string, JsonValue>> &
    members() const noexcept
    {
        return members_;
    }

    // Returns the last member with the given name, or nullptr. ffprobe never
    // emits duplicate keys; last-wins keeps the parser deterministic if a
    // malicious or broken backend does.
    [[nodiscard]] const JsonValue *
    find(std::string_view name) const noexcept;

private:
    friend struct JsonParser;

    Type type_ = Type::Null;
    bool bool_ = false;
    std::string text_;
    std::vector<JsonValue> elements_;
    std::vector<std::pair<std::string, JsonValue>> members_;
};

struct JsonParseError
{
    std::string message;
    std::size_t byteOffset = 0;
};

struct JsonParseLimits
{
    std::size_t maxDepth = 32;
    std::size_t maxStringLength = 64u * 1024u;
    std::size_t maxContainerElements = 4096;
    std::size_t maxInputBytes = 8u * 1024u * 1024u;
};

// Parses exactly one UTF-8 JSON value with optional surrounding whitespace.
// The parser is strict: trailing data, control characters in strings, invalid
// escapes, invalid UTF-8, excessive nesting, and excessive element counts are
// rejected. It never executes or interprets string contents.
[[nodiscard]] core::errors::Result<JsonValue, JsonParseError>
parseJson(std::string_view input, const JsonParseLimits &limits = {});

// True when the bytes are well-formed UTF-8. Used for backend output and
// metadata text; invalid sequences are rejected rather than repaired.
[[nodiscard]] bool isValidUtf8(std::string_view text) noexcept;

} // namespace keymist::media::probe
