#include "JsonValue.h"

#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::project_io::detail
{

namespace
{

constexpr bool isJsonWhitespace(char value) noexcept
{
    return value == ' ' || value == '\t' || value == '\r' || value == '\n';
}

constexpr bool isDigit(char value) noexcept
{
    return value >= '0' && value <= '9';
}

constexpr int hexValue(char value) noexcept
{
    if (value >= '0' && value <= '9')
    {
        return value - '0';
    }

    if (value >= 'a' && value <= 'f')
    {
        return value - 'a' + 10;
    }

    if (value >= 'A' && value <= 'F')
    {
        return value - 'A' + 10;
    }

    return -1;
}

void appendUtf8(std::string &out, std::uint32_t codepoint)
{
    if (codepoint <= 0x7fU)
    {
        out.push_back(static_cast<char>(codepoint));
    }
    else if (codepoint <= 0x7ffU)
    {
        out.push_back(static_cast<char>(0xc0U | (codepoint >> 6U)));
        out.push_back(static_cast<char>(0x80U | (codepoint & 0x3fU)));
    }
    else if (codepoint <= 0xffffU)
    {
        out.push_back(static_cast<char>(0xe0U | (codepoint >> 12U)));
        out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3fU)));
        out.push_back(static_cast<char>(0x80U | (codepoint & 0x3fU)));
    }
    else
    {
        out.push_back(static_cast<char>(0xf0U | (codepoint >> 18U)));
        out.push_back(static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3fU)));
        out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3fU)));
        out.push_back(static_cast<char>(0x80U | (codepoint & 0x3fU)));
    }
}

class Parser final
{
public:
    Parser(std::string_view input, const JsonLimits &limits)
        : input_(input), limits_(limits)
    {
    }

    [[nodiscard]] core::errors::Result<JsonValue, JsonParseError> parse()
    {
        if (input_.size() > limits_.maxBytes)
        {
            return fail("JSON input exceeds the size limit");
        }

        skipWhitespace();
        JsonValue value;

        if (!parseValue(value, 1))
        {
            return core::errors::Result<JsonValue, JsonParseError>::failure(
                error_);
        }

        skipWhitespace();

        if (position_ != input_.size())
        {
            return fail("trailing data after the JSON value");
        }

        return core::errors::Result<JsonValue, JsonParseError>::success(
            std::move(value));
    }

private:
    [[nodiscard]] core::errors::Result<JsonValue, JsonParseError>
    fail(std::string message)
    {
        error_.offset = position_;
        error_.message = std::move(message);
        return core::errors::Result<JsonValue, JsonParseError>::failure(error_);
    }

    void skipWhitespace() noexcept
    {
        while (position_ < input_.size() &&
               isJsonWhitespace(input_[position_]))
        {
            ++position_;
        }
    }

    [[nodiscard]] bool parseValue(JsonValue &out, std::size_t depth)
    {
        if (depth > limits_.maxDepth)
        {
            error_ = {position_, "JSON nesting depth exceeds the limit"};
            return false;
        }

        if (position_ >= input_.size())
        {
            error_ = {position_, "unexpected end of JSON input"};
            return false;
        }

        const char current = input_[position_];

        switch (current)
        {
        case '{':
            return parseObject(out, depth);
        case '[':
            return parseArray(out, depth);
        case '"': {
            std::string text;
            if (!parseString(text))
            {
                return false;
            }
            out = JsonValue::string(std::move(text));
            return true;
        }
        case 't':
            if (consumeLiteral("true"))
            {
                out = JsonValue::boolean(true);
                return true;
            }
            return false;
        case 'f':
            if (consumeLiteral("false"))
            {
                out = JsonValue::boolean(false);
                return true;
            }
            return false;
        case 'n':
            if (consumeLiteral("null"))
            {
                out = JsonValue::null();
                return true;
            }
            return false;
        default:
            if (current == '-' || isDigit(current))
            {
                std::string token;
                if (!parseNumber(token))
                {
                    return false;
                }
                out = JsonValue::number(std::move(token));
                return true;
            }

            error_ = {position_, "unexpected character in JSON value"};
            return false;
        }
    }

    [[nodiscard]] bool consumeLiteral(std::string_view literal)
    {
        if (input_.substr(position_, literal.size()) != literal)
        {
            error_ = {position_, "invalid JSON literal"};
            return false;
        }

        position_ += literal.size();
        return true;
    }

    [[nodiscard]] bool parseObject(JsonValue &out, std::size_t depth)
    {
        ++position_; // '{'
        skipWhitespace();

        JsonValue::Object members;

        if (position_ < input_.size() && input_[position_] == '}')
        {
            ++position_;
            out = JsonValue::object(std::move(members));
            return true;
        }

        while (true)
        {
            if (members.size() >= limits_.maxCollectionElements)
            {
                error_ = {position_, "JSON object has too many members"};
                return false;
            }

            skipWhitespace();

            if (position_ >= input_.size() || input_[position_] != '"')
            {
                error_ = {position_, "JSON object key must be a string"};
                return false;
            }

            std::string key;
            if (!parseString(key))
            {
                return false;
            }

            for (const auto &member : members)
            {
                if (member.first == key)
                {
                    error_ = {position_, "duplicate JSON object key"};
                    return false;
                }
            }

            skipWhitespace();

            if (position_ >= input_.size() || input_[position_] != ':')
            {
                error_ = {position_, "expected ':' after JSON object key"};
                return false;
            }

            ++position_;
            skipWhitespace();

            JsonValue value;
            if (!parseValue(value, depth + 1))
            {
                return false;
            }

            members.emplace_back(std::move(key), std::move(value));
            skipWhitespace();

            if (position_ >= input_.size())
            {
                error_ = {position_, "unterminated JSON object"};
                return false;
            }

            if (input_[position_] == ',')
            {
                ++position_;
                continue;
            }

            if (input_[position_] == '}')
            {
                ++position_;
                break;
            }

            error_ = {position_, "expected ',' or '}' in JSON object"};
            return false;
        }

        out = JsonValue::object(std::move(members));
        return true;
    }

    [[nodiscard]] bool parseArray(JsonValue &out, std::size_t depth)
    {
        ++position_; // '['
        skipWhitespace();

        JsonValue::Array elements;

        if (position_ < input_.size() && input_[position_] == ']')
        {
            ++position_;
            out = JsonValue::array(std::move(elements));
            return true;
        }

        while (true)
        {
            if (elements.size() >= limits_.maxCollectionElements)
            {
                error_ = {position_, "JSON array has too many elements"};
                return false;
            }

            JsonValue value;
            if (!parseValue(value, depth + 1))
            {
                return false;
            }

            elements.push_back(std::move(value));
            skipWhitespace();

            if (position_ >= input_.size())
            {
                error_ = {position_, "unterminated JSON array"};
                return false;
            }

            if (input_[position_] == ',')
            {
                ++position_;
                skipWhitespace();
                continue;
            }

            if (input_[position_] == ']')
            {
                ++position_;
                break;
            }

            error_ = {position_, "expected ',' or ']' in JSON array"};
            return false;
        }

        out = JsonValue::array(std::move(elements));
        return true;
    }

    [[nodiscard]] bool parseString(std::string &out)
    {
        if (position_ >= input_.size() || input_[position_] != '"')
        {
            error_ = {position_, "expected JSON string"};
            return false;
        }

        ++position_;
        out.clear();

        while (position_ < input_.size())
        {
            const char current = input_[position_];

            if (current == '"')
            {
                ++position_;

                if (out.size() > limits_.maxStringBytes)
                {
                    error_ = {position_, "JSON string exceeds the length limit"};
                    return false;
                }

                if (!isValidUtf8(out))
                {
                    error_ = {position_, "JSON string is not valid UTF-8"};
                    return false;
                }

                return true;
            }

            if (current == '\\')
            {
                ++position_;

                if (position_ >= input_.size())
                {
                    error_ = {position_, "unterminated JSON escape"};
                    return false;
                }

                const char escape = input_[position_++];

                switch (escape)
                {
                case '"':
                    out.push_back('"');
                    break;
                case '\\':
                    out.push_back('\\');
                    break;
                case '/':
                    out.push_back('/');
                    break;
                case 'b':
                    out.push_back('\b');
                    break;
                case 'f':
                    out.push_back('\f');
                    break;
                case 'n':
                    out.push_back('\n');
                    break;
                case 'r':
                    out.push_back('\r');
                    break;
                case 't':
                    out.push_back('\t');
                    break;
                case 'u': {
                    std::uint32_t codepoint = 0;
                    if (!parseHex4(codepoint))
                    {
                        return false;
                    }

                    if (codepoint >= 0xd800U && codepoint <= 0xdbffU)
                    {
                        if (position_ + 6 > input_.size() ||
                            input_[position_] != '\\' ||
                            input_[position_ + 1] != 'u')
                        {
                            error_ = {position_,
                                      "high surrogate without a low surrogate"};
                            return false;
                        }

                        position_ += 2;
                        std::uint32_t low = 0;
                        if (!parseHex4(low))
                        {
                            return false;
                        }

                        if (low < 0xdc00U || low > 0xdfffU)
                        {
                            error_ = {position_, "invalid low surrogate"};
                            return false;
                        }

                        codepoint =
                            0x10000U + ((codepoint - 0xd800U) << 10U) +
                            (low - 0xdc00U);
                    }
                    else if (codepoint >= 0xdc00U && codepoint <= 0xdfffU)
                    {
                        error_ = {position_, "unexpected low surrogate"};
                        return false;
                    }

                    appendUtf8(out, codepoint);
                    break;
                }
                default:
                    error_ = {position_, "invalid JSON escape"};
                    return false;
                }
            }
            else
            {
                if (static_cast<unsigned char>(current) < 0x20U)
                {
                    error_ = {position_,
                              "unescaped control character in JSON string"};
                    return false;
                }

                out.push_back(current);
                ++position_;
            }

            if (out.size() > limits_.maxStringBytes)
            {
                error_ = {position_, "JSON string exceeds the length limit"};
                return false;
            }
        }

        error_ = {position_, "unterminated JSON string"};
        return false;
    }

    [[nodiscard]] bool parseHex4(std::uint32_t &value)
    {
        if (position_ + 4 > input_.size())
        {
            error_ = {position_, "truncated \\u escape"};
            return false;
        }

        value = 0;

        for (int index = 0; index < 4; ++index)
        {
            const int digit = hexValue(input_[position_++]);
            if (digit < 0)
            {
                error_ = {position_, "invalid hexadecimal digit in \\u escape"};
                return false;
            }

            value = (value << 4U) | static_cast<std::uint32_t>(digit);
        }

        return true;
    }

    [[nodiscard]] bool parseNumber(std::string &out)
    {
        const std::size_t start = position_;

        if (position_ < input_.size() && input_[position_] == '-')
        {
            ++position_;
        }

        if (position_ >= input_.size())
        {
            error_ = {position_, "truncated JSON number"};
            return false;
        }

        if (input_[position_] == '0')
        {
            ++position_;
        }
        else if (input_[position_] >= '1' && input_[position_] <= '9')
        {
            while (position_ < input_.size() && isDigit(input_[position_]))
            {
                ++position_;
            }
        }
        else
        {
            error_ = {position_, "invalid JSON number"};
            return false;
        }

        if (position_ < input_.size() && input_[position_] == '.')
        {
            ++position_;

            if (position_ >= input_.size() || !isDigit(input_[position_]))
            {
                error_ = {position_, "invalid JSON number fraction"};
                return false;
            }

            while (position_ < input_.size() && isDigit(input_[position_]))
            {
                ++position_;
            }
        }

        if (position_ < input_.size() &&
            (input_[position_] == 'e' || input_[position_] == 'E'))
        {
            ++position_;

            if (position_ < input_.size() &&
                (input_[position_] == '+' || input_[position_] == '-'))
            {
                ++position_;
            }

            if (position_ >= input_.size() || !isDigit(input_[position_]))
            {
                error_ = {position_, "invalid JSON number exponent"};
                return false;
            }

            while (position_ < input_.size() && isDigit(input_[position_]))
            {
                ++position_;
            }
        }

        out.assign(input_.substr(start, position_ - start));
        return true;
    }

    std::string_view input_;
    const JsonLimits &limits_;
    std::size_t position_ = 0;
    JsonParseError error_;
};

} // namespace

JsonValue JsonValue::null()
{
    return JsonValue{};
}

JsonValue JsonValue::boolean(bool value)
{
    JsonValue result;
    result.type_ = Type::Bool;
    result.bool_ = value;
    return result;
}

JsonValue JsonValue::number(std::string token)
{
    JsonValue result;
    result.type_ = Type::Number;
    result.text_ = std::move(token);
    return result;
}

JsonValue JsonValue::string(std::string value)
{
    JsonValue result;
    result.type_ = Type::String;
    result.text_ = std::move(value);
    return result;
}

JsonValue JsonValue::array(Array value)
{
    JsonValue result;
    result.type_ = Type::Array;
    result.elements_ = std::move(value);
    return result;
}

JsonValue JsonValue::object(Object value)
{
    JsonValue result;
    result.type_ = Type::Object;
    result.members_ = std::move(value);
    return result;
}

const JsonValue *JsonValue::find(std::string_view key) const noexcept
{
    if (type_ != Type::Object)
    {
        return nullptr;
    }

    for (const auto &member : members_)
    {
        if (member.first == key)
        {
            return &member.second;
        }
    }

    return nullptr;
}

bool isValidUtf8(std::string_view text) noexcept
{
    std::size_t index = 0;

    while (index < text.size())
    {
        const unsigned char first =
            static_cast<unsigned char>(text[index]);

        if (first <= 0x7fU)
        {
            ++index;
            continue;
        }

        std::size_t length = 0;
        std::uint32_t codepoint = 0;

        if ((first & 0xe0U) == 0xc0U)
        {
            length = 2;
            codepoint = first & 0x1fU;

            if (codepoint == 0)
            {
                return false;
            }
        }
        else if ((first & 0xf0U) == 0xe0U)
        {
            length = 3;
            codepoint = first & 0x0fU;
        }
        else if ((first & 0xf8U) == 0xf0U)
        {
            length = 4;
            codepoint = first & 0x07U;
        }
        else
        {
            return false;
        }

        if (index + length > text.size())
        {
            return false;
        }

        for (std::size_t offset = 1; offset < length; ++offset)
        {
            const unsigned char continuation =
                static_cast<unsigned char>(text[index + offset]);

            if ((continuation & 0xc0U) != 0x80U)
            {
                return false;
            }

            codepoint = (codepoint << 6U) | (continuation & 0x3fU);
        }

        if ((length == 2 && codepoint < 0x80U) ||
            (length == 3 && codepoint < 0x800U) ||
            (length == 4 && codepoint < 0x10000U) ||
            (codepoint >= 0xd800U && codepoint <= 0xdfffU) ||
            codepoint > 0x10ffffU)
        {
            return false;
        }

        index += length;
    }

    return true;
}

core::errors::Result<JsonValue, JsonParseError>
parseJson(std::string_view input, const JsonLimits &limits)
{
    Parser parser(input, limits);
    return parser.parse();
}

void JsonWriter::fail(std::string message)
{
    if (error_.empty())
    {
        error_ = std::move(message);
    }
}

void JsonWriter::appendChar(char value)
{
    output_.push_back(value);
}

void JsonWriter::beforeValue()
{
    if (!ok())
    {
        return;
    }

    if (stack_.empty())
    {
        if (rootWritten_)
        {
            fail("JSON writer already wrote a root value");
            return;
        }

        rootWritten_ = true;
        return;
    }

    Container &container = stack_.back();

    if (container.object)
    {
        if (!container.expectingValue)
        {
            fail("JSON object value has no key");
            return;
        }

        container.expectingValue = false;
    }
    else if (container.count > 0)
    {
        appendChar(',');
    }

    ++container.count;
}

void JsonWriter::writeString(std::string_view value)
{
    if (value.size() > maxStringBytes_)
    {
        fail("JSON string exceeds the length limit");
        return;
    }

    if (!isValidUtf8(value))
    {
        fail("JSON string is not valid UTF-8");
        return;
    }

    appendChar('"');

    static constexpr char kHex[] = "0123456789abcdef";

    for (const char raw : value)
    {
        const unsigned char byte = static_cast<unsigned char>(raw);

        switch (raw)
        {
        case '"':
            output_ += "\\\"";
            break;
        case '\\':
            output_ += "\\\\";
            break;
        case '\b':
            output_ += "\\b";
            break;
        case '\f':
            output_ += "\\f";
            break;
        case '\n':
            output_ += "\\n";
            break;
        case '\r':
            output_ += "\\r";
            break;
        case '\t':
            output_ += "\\t";
            break;
        default:
            if (byte < 0x20U)
            {
                output_ += "\\u00";
                appendChar(kHex[(byte >> 4U) & 0x0fU]);
                appendChar(kHex[byte & 0x0fU]);
            }
            else
            {
                appendChar(raw);
            }
            break;
        }
    }

    appendChar('"');
}

void JsonWriter::beginObject()
{
    beforeValue();
    appendChar('{');
    stack_.push_back(Container{true, false, 0});
}

void JsonWriter::endObject()
{
    if (!ok())
    {
        return;
    }

    if (stack_.empty() || !stack_.back().object)
    {
        fail("JSON writer object stack is unbalanced");
        return;
    }

    if (stack_.back().expectingValue)
    {
        fail("JSON object key has no value");
        return;
    }

    stack_.pop_back();
    appendChar('}');
}

void JsonWriter::beginArray()
{
    beforeValue();
    appendChar('[');
    stack_.push_back(Container{false, false, 0});
}

void JsonWriter::endArray()
{
    if (!ok())
    {
        return;
    }

    if (stack_.empty() || stack_.back().object)
    {
        fail("JSON writer array stack is unbalanced");
        return;
    }

    stack_.pop_back();
    appendChar(']');
}

void JsonWriter::key(std::string_view key)
{
    if (!ok())
    {
        return;
    }

    if (stack_.empty() || !stack_.back().object)
    {
        fail("JSON object key written outside an object");
        return;
    }

    Container &container = stack_.back();

    if (container.expectingValue)
    {
        fail("JSON object key written before the previous value");
        return;
    }

    if (container.count > 0)
    {
        appendChar(',');
    }

    writeString(key);

    if (!ok())
    {
        return;
    }

    appendChar(':');
    container.expectingValue = true;
}

void JsonWriter::string(std::string_view value)
{
    beforeValue();

    if (ok())
    {
        writeString(value);
    }
}

void JsonWriter::number(std::int64_t value)
{
    beforeValue();

    if (!ok())
    {
        return;
    }

    char buffer[32];
    const auto result =
        std::to_chars(buffer, buffer + sizeof(buffer), value);

    if (result.ec != std::errc{})
    {
        fail("cannot format JSON integer");
        return;
    }

    output_.append(buffer, result.ptr);
}

void JsonWriter::number(std::uint64_t value)
{
    beforeValue();

    if (!ok())
    {
        return;
    }

    char buffer[32];
    const auto result =
        std::to_chars(buffer, buffer + sizeof(buffer), value);

    if (result.ec != std::errc{})
    {
        fail("cannot format JSON integer");
        return;
    }

    output_.append(buffer, result.ptr);
}

void JsonWriter::number(std::int32_t value)
{
    number(static_cast<std::int64_t>(value));
}

void JsonWriter::number(std::uint32_t value)
{
    number(static_cast<std::uint64_t>(value));
}

void JsonWriter::number(std::int16_t value)
{
    number(static_cast<std::int64_t>(value));
}

void JsonWriter::number(std::uint16_t value)
{
    number(static_cast<std::uint64_t>(value));
}

void JsonWriter::boolean(bool value)
{
    beforeValue();

    if (!ok())
    {
        return;
    }

    output_ += value ? "true" : "false";
}

void JsonWriter::null()
{
    beforeValue();

    if (ok())
    {
        output_ += "null";
    }
}

} // namespace keymist::project_io::detail
