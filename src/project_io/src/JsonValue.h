#pragma once

#include "keymist/core/errors/Result.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keymist::project_io::detail
{

// A strict JSON value used only by the project-file reader and writer. Numbers
// keep their original token text so signed and unsigned integers are parsed
// exactly, without ever passing through a floating-point value.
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

    using Array = std::vector<JsonValue>;
    using Object = std::vector<std::pair<std::string, JsonValue>>;

    JsonValue() = default;

    [[nodiscard]] static JsonValue null();
    [[nodiscard]] static JsonValue boolean(bool value);
    [[nodiscard]] static JsonValue number(std::string token);
    [[nodiscard]] static JsonValue string(std::string value);
    [[nodiscard]] static JsonValue array(Array value);
    [[nodiscard]] static JsonValue object(Object value);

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

    // The original number token or decoded string bytes.
    [[nodiscard]] const std::string &text() const noexcept
    {
        return text_;
    }

    [[nodiscard]] const Array &elements() const noexcept
    {
        return elements_;
    }

    [[nodiscard]] const Object &members() const noexcept
    {
        return members_;
    }

    // Returns nullptr when the key is absent. Keys are unique; the parser
    // rejects duplicates.
    [[nodiscard]] const JsonValue *find(std::string_view key) const noexcept;

private:
    Type type_ = Type::Null;
    bool bool_ = false;
    std::string text_;
    Array elements_;
    Object members_;
};

struct JsonParseError
{
    std::size_t offset = 0;
    std::string message;
};

struct JsonLimits
{
    std::size_t maxBytes = 64U * 1024U * 1024U;
    std::size_t maxDepth = 32U;
    std::size_t maxStringBytes = 1024U * 1024U;
    std::size_t maxCollectionElements = 100000U;
};

// Strict UTF-8 validation: rejects overlong forms, surrogate code points, code
// points above U+10FFFF, and truncated sequences.
[[nodiscard]] bool isValidUtf8(std::string_view text) noexcept;

// Parses exactly one JSON value. Whitespace is allowed only around the value
// and between tokens. Comments, trailing data, duplicate object keys, invalid
// escapes, and numbers outside the JSON grammar are rejected.
[[nodiscard]] core::errors::Result<JsonValue, JsonParseError>
parseJson(std::string_view input, const JsonLimits &limits);

// Deterministic compact JSON writer. The writer reports the first failure
// instead of throwing, so callers can map it to a normal Result.
class JsonWriter final
{
public:
    explicit JsonWriter(std::size_t maxStringBytes) noexcept
        : maxStringBytes_(maxStringBytes)
    {
    }

    void beginObject();
    void endObject();
    void beginArray();
    void endArray();
    void key(std::string_view key);
    void string(std::string_view value);
    void number(std::int64_t value);
    void number(std::uint64_t value);
    void number(std::int32_t value);
    void number(std::uint32_t value);
    void number(std::int16_t value);
    void number(std::uint16_t value);
    void boolean(bool value);
    void null();

    // Records a caller-detected encoding failure. The first error is kept.
    void setError(std::string message)
    {
        fail(std::move(message));
    }

    [[nodiscard]] bool ok() const noexcept
    {
        return error_.empty();
    }

    [[nodiscard]] const std::string &error() const noexcept
    {
        return error_;
    }

    [[nodiscard]] std::string take()
    {
        return std::move(output_);
    }

private:
    struct Container
    {
        bool object = false;
        bool expectingValue = false;
        std::size_t count = 0;
    };

    void beforeValue();
    void writeString(std::string_view value);
    void appendChar(char value);
    void fail(std::string message);

    std::string output_;
    std::vector<Container> stack_;
    bool rootWritten_ = false;
    std::size_t maxStringBytes_ = 0;
    std::string error_;
};

} // namespace keymist::project_io::detail
