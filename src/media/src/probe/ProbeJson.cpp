#include "keymist/media/probe/ProbeJson.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

namespace keymist::media::probe
{

namespace
{

constexpr bool isWhitespace(char value) noexcept
{
    return value == ' ' || value == '\t' || value == '\r' || value == '\n';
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
    if (codepoint <= 0x7f)
    {
        out.push_back(static_cast<char>(codepoint));
    }
    else if (codepoint <= 0x7ff)
    {
        out.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
    else if (codepoint <= 0xffff)
    {
        out.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
    else
    {
        out.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
}

} // namespace

bool isValidUtf8(std::string_view text) noexcept
{
    std::size_t index = 0;

    while (index < text.size())
    {
        const unsigned char lead = static_cast<unsigned char>(text[index]);

        if (lead <= 0x7f)
        {
            ++index;
            continue;
        }

        std::size_t length = 0;
        std::uint32_t codepoint = 0;

        if ((lead & 0xe0) == 0xc0)
        {
            length = 2;
            codepoint = lead & 0x1f;
        }
        else if ((lead & 0xf0) == 0xe0)
        {
            length = 3;
            codepoint = lead & 0x0f;
        }
        else if ((lead & 0xf8) == 0xf0)
        {
            length = 4;
            codepoint = lead & 0x07;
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

            if ((continuation & 0xc0) != 0x80)
            {
                return false;
            }

            codepoint = (codepoint << 6) | (continuation & 0x3f);
        }

        // Reject overlong encodings, UTF-16 surrogate code points, and values
        // outside the Unicode range.
        if ((length == 2 && codepoint < 0x80) ||
            (length == 3 && codepoint < 0x800) ||
            (length == 4 && codepoint < 0x10000) ||
            (codepoint >= 0xd800 && codepoint <= 0xdfff) ||
            codepoint > 0x10ffff)
        {
            return false;
        }

        index += length;
    }

    return true;
}

struct JsonParser
{
    std::string_view input;
    JsonParseLimits limits;
    std::size_t position = 0;
    std::string error;
    std::size_t errorOffset = 0;
    bool failed = false;

    [[nodiscard]] bool atEnd() const noexcept
    {
        return position >= input.size();
    }

    [[nodiscard]] char peek() const noexcept
    {
        return atEnd() ? '\0' : input[position];
    }

    bool fail(std::string message, std::size_t offset)
    {
        if (!failed)
        {
            failed = true;
            error = std::move(message);
            errorOffset = offset;
        }

        return false;
    }

    void skipWhitespace() noexcept
    {
        while (!atEnd() && isWhitespace(input[position]))
        {
            ++position;
        }
    }

    bool expect(char value)
    {
        if (atEnd() || input[position] != value)
        {
            return fail(std::string("expected '") + value + "'", position);
        }

        ++position;
        return true;
    }

    bool parseHex4(std::uint32_t &value)
    {
        if (position + 4 > input.size())
        {
            return fail("incomplete unicode escape", position);
        }

        value = 0;

        for (int index = 0; index < 4; ++index)
        {
            const int digit = hexValue(input[position + static_cast<std::size_t>(index)]);

            if (digit < 0)
            {
                return fail("invalid unicode escape", position);
            }

            value = (value << 4) | static_cast<std::uint32_t>(digit);
        }

        position += 4;
        return true;
    }

    bool parseString(std::string &out)
    {
        const std::size_t start = position;

        if (!expect('"'))
        {
            return false;
        }

        out.clear();

        while (!atEnd())
        {
            const char value = input[position++];

            if (value == '"')
            {
                return true;
            }

            if (static_cast<unsigned char>(value) < 0x20)
            {
                return fail("unescaped control character in string", position - 1);
            }

            if (value != '\\')
            {
                out.push_back(value);

                if (out.size() > limits.maxStringLength)
                {
                    return fail("string exceeds the configured limit", start);
                }

                continue;
            }

            if (atEnd())
            {
                return fail("unterminated escape sequence", position);
            }

            const char escape = input[position++];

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
            case 'u':
            {
                std::uint32_t codepoint = 0;

                if (!parseHex4(codepoint))
                {
                    return false;
                }

                if (codepoint >= 0xd800 && codepoint <= 0xdbff)
                {
                    if (position + 1 >= input.size() || input[position] != '\\' ||
                        input[position + 1] != 'u')
                    {
                        return fail("high surrogate without a low surrogate",
                                    position);
                    }

                    position += 2;

                    std::uint32_t low = 0;

                    if (!parseHex4(low))
                    {
                        return false;
                    }

                    if (low < 0xdc00 || low > 0xdfff)
                    {
                        return fail("invalid low surrogate", position - 4);
                    }

                    codepoint =
                        0x10000 + ((codepoint - 0xd800) << 10) + (low - 0xdc00);
                }
                else if (codepoint >= 0xdc00 && codepoint <= 0xdfff)
                {
                    return fail("unexpected low surrogate", position - 4);
                }

                appendUtf8(out, codepoint);
                break;
            }
            default:
                return fail("invalid escape sequence", position - 1);
            }

            if (out.size() > limits.maxStringLength)
            {
                return fail("string exceeds the configured limit", start);
            }
        }

        return fail("unterminated string", start);
    }

    bool parseNumber(std::string &out)
    {
        const std::size_t start = position;

        if (peek() == '-')
        {
            ++position;
        }

        if (atEnd())
        {
            return fail("incomplete number", start);
        }

        if (peek() == '0')
        {
            ++position;

            if (!atEnd() && peek() >= '0' && peek() <= '9')
            {
                return fail("leading zero in number", start);
            }
        }
        else if (peek() >= '1' && peek() <= '9')
        {
            while (!atEnd() && peek() >= '0' && peek() <= '9')
            {
                ++position;
            }
        }
        else
        {
            return fail("invalid number", start);
        }

        if (!atEnd() && peek() == '.')
        {
            ++position;

            if (atEnd() || peek() < '0' || peek() > '9')
            {
                return fail("fraction has no digits", start);
            }

            while (!atEnd() && peek() >= '0' && peek() <= '9')
            {
                ++position;
            }
        }

        if (!atEnd() && (peek() == 'e' || peek() == 'E'))
        {
            ++position;

            if (!atEnd() && (peek() == '+' || peek() == '-'))
            {
                ++position;
            }

            if (atEnd() || peek() < '0' || peek() > '9')
            {
                return fail("exponent has no digits", start);
            }

            while (!atEnd() && peek() >= '0' && peek() <= '9')
            {
                ++position;
            }
        }

        out.assign(input.substr(start, position - start));
        return true;
    }

    bool parseValue(JsonValue &out, std::size_t depth)
    {
        if (depth > limits.maxDepth)
        {
            return fail("JSON nesting exceeds the configured limit", position);
        }

        skipWhitespace();

        if (atEnd())
        {
            return fail("unexpected end of input", position);
        }

        const std::size_t start = position;

        switch (peek())
        {
        case 'n':
            if (input.substr(position, 4) == "null")
            {
                position += 4;
                out = JsonValue{};
                return true;
            }
            return fail("invalid literal", start);
        case 't':
            if (input.substr(position, 4) == "true")
            {
                position += 4;
                out.type_ = JsonValue::Type::Bool;
                out.bool_ = true;
                return true;
            }
            return fail("invalid literal", start);
        case 'f':
            if (input.substr(position, 5) == "false")
            {
                position += 5;
                out.type_ = JsonValue::Type::Bool;
                out.bool_ = false;
                return true;
            }
            return fail("invalid literal", start);
        case '"':
        {
            std::string value;
            if (!parseString(value))
            {
                return false;
            }

            out.type_ = JsonValue::Type::String;
            out.text_ = std::move(value);
            return true;
        }
        case '[':
            return parseArray(out, depth);
        case '{':
            return parseObject(out, depth);
        default:
            if (peek() == '-' || (peek() >= '0' && peek() <= '9'))
            {
                std::string value;
                if (!parseNumber(value))
                {
                    return false;
                }

                out.type_ = JsonValue::Type::Number;
                out.text_ = std::move(value);
                return true;
            }
            return fail("unexpected character", position);
        }
    }

    bool parseArray(JsonValue &out, std::size_t depth)
    {
        const std::size_t start = position;

        if (!expect('['))
        {
            return false;
        }

        out.type_ = JsonValue::Type::Array;
        out.elements_.clear();

        skipWhitespace();

        if (!atEnd() && peek() == ']')
        {
            ++position;
            return true;
        }

        for (;;)
        {
            if (out.elements_.size() >= limits.maxContainerElements)
            {
                return fail("array exceeds the configured element limit", start);
            }

            JsonValue element;

            if (!parseValue(element, depth + 1))
            {
                return false;
            }

            out.elements_.push_back(std::move(element));
            skipWhitespace();

            if (atEnd())
            {
                return fail("unterminated array", start);
            }

            if (peek() == ',')
            {
                ++position;
                skipWhitespace();

                if (!atEnd() && peek() == ']')
                {
                    return fail("trailing comma in array", position);
                }

                continue;
            }

            if (peek() == ']')
            {
                ++position;
                return true;
            }

            return fail("expected ',' or ']' in array", position);
        }
    }

    bool parseObject(JsonValue &out, std::size_t depth)
    {
        const std::size_t start = position;

        if (!expect('{'))
        {
            return false;
        }

        out.type_ = JsonValue::Type::Object;
        out.members_.clear();

        skipWhitespace();

        if (!atEnd() && peek() == '}')
        {
            ++position;
            return true;
        }

        for (;;)
        {
            if (out.members_.size() >= limits.maxContainerElements)
            {
                return fail("object exceeds the configured member limit", start);
            }

            std::string key;

            if (!parseString(key))
            {
                return false;
            }

            skipWhitespace();

            if (!expect(':'))
            {
                return false;
            }

            JsonValue value;

            if (!parseValue(value, depth + 1))
            {
                return false;
            }

            // Last value wins for a duplicate key. The object stays
            // deterministic without trusting the backend to be well behaved.
            bool replaced = false;

            for (auto &member : out.members_)
            {
                if (member.first == key)
                {
                    member.second = std::move(value);
                    replaced = true;
                    break;
                }
            }

            if (!replaced)
            {
                out.members_.emplace_back(std::move(key), std::move(value));
            }

            skipWhitespace();

            if (atEnd())
            {
                return fail("unterminated object", start);
            }

            if (peek() == ',')
            {
                ++position;
                skipWhitespace();

                if (!atEnd() && peek() == '}')
                {
                    return fail("trailing comma in object", position);
                }

                continue;
            }

            if (peek() == '}')
            {
                ++position;
                return true;
            }

            return fail("expected ',' or '}' in object", position);
        }
    }
};

const JsonValue *JsonValue::find(std::string_view name) const noexcept
{
    if (type_ != Type::Object)
    {
        return nullptr;
    }

    // Iterate backwards so the last duplicate wins, matching the parser.
    for (auto iterator = members_.rbegin(); iterator != members_.rend();
         ++iterator)
    {
        if (iterator->first == name)
        {
            return &iterator->second;
        }
    }

    return nullptr;
}

core::errors::Result<JsonValue, JsonParseError>
parseJson(std::string_view input, const JsonParseLimits &limits)
{
    if (input.size() > limits.maxInputBytes)
    {
        return core::errors::Result<JsonValue, JsonParseError>::failure(
            JsonParseError{"JSON input exceeds the configured limit", 0});
    }

    if (!isValidUtf8(input))
    {
        return core::errors::Result<JsonValue, JsonParseError>::failure(
            JsonParseError{"JSON input is not valid UTF-8", 0});
    }

    JsonParser parser;
    parser.input = input;
    parser.limits = limits;

    parser.skipWhitespace();

    JsonValue value;

    if (!parser.parseValue(value, 0))
    {
        return core::errors::Result<JsonValue, JsonParseError>::failure(
            JsonParseError{parser.error.empty() ? "invalid JSON" : parser.error,
                           parser.errorOffset});
    }

    parser.skipWhitespace();

    if (!parser.atEnd())
    {
        return core::errors::Result<JsonValue, JsonParseError>::failure(
            JsonParseError{"trailing data after JSON value", parser.position});
    }

    return core::errors::Result<JsonValue, JsonParseError>::success(
        std::move(value));
}

} // namespace keymist::media::probe
