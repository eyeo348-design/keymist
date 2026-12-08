#pragma once

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace keymist::media::probe::detail
{

// Converts a filesystem path to UTF-8 bytes. std::filesystem::path::string()
// uses the active code page on Windows, which would corrupt non-ASCII paths.
inline std::string pathToUtf8(const std::filesystem::path &path)
{
    const std::u8string value = path.u8string();
    return std::string(reinterpret_cast<const char *>(value.data()), value.size());
}

inline std::string trimAscii(std::string_view text)
{
    std::size_t begin = 0;
    std::size_t end = text.size();

    while (begin < end &&
           (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r' ||
            text[begin] == '\n'))
    {
        ++begin;
    }

    while (end > begin &&
           (text[end - 1] == ' ' || text[end - 1] == '\t' ||
            text[end - 1] == '\r' || text[end - 1] == '\n'))
    {
        --end;
    }

    return std::string(text.substr(begin, end - begin));
}

inline std::string lowerAscii(std::string_view text)
{
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char value) {
                       return static_cast<char>(value >= 'A' && value <= 'Z'
                                                    ? value - 'A' + 'a'
                                                    : value);
                   });
    return result;
}

inline bool containsAsciiCaseInsensitive(std::string_view haystack,
                                         std::string_view needle)
{
    return lowerAscii(haystack).find(lowerAscii(needle)) != std::string::npos;
}

// Replaces control bytes and bounds text intended for an error detail. Backend
// output is untrusted and must not be able to forge multi-line log entries or
// grow a diagnostic without limit.
inline std::string sanitizeDiagnostic(std::string_view text,
                                      std::size_t maxLength = 1024)
{
    std::string result;
    result.reserve(std::min(text.size(), maxLength));

    for (const char value : text)
    {
        const unsigned char byte = static_cast<unsigned char>(value);

        if (result.size() >= maxLength)
        {
            result.append("...");
            break;
        }

        if (byte == '\n' || byte == '\r' || byte == '\t')
        {
            result.push_back(' ');
        }
        else if (byte < 0x20 || byte == 0x7f)
        {
            result.push_back('?');
        }
        else
        {
            result.push_back(value);
        }
    }

    return trimAscii(result);
}

// Strict non-negative decimal integer. No sign, no whitespace, no suffixes.
inline std::optional<std::uint64_t> parseUnsigned(std::string_view text)
{
    if (text.empty())
    {
        return std::nullopt;
    }

    std::uint64_t value = 0;
    const auto result =
        std::from_chars(text.data(), text.data() + text.size(), value);

    if (result.ec != std::errc{} ||
        result.ptr != text.data() + text.size())
    {
        return std::nullopt;
    }

    return value;
}

inline std::optional<std::int64_t> parseSigned(std::string_view text)
{
    if (text.empty())
    {
        return std::nullopt;
    }

    std::int64_t value = 0;
    const auto result =
        std::from_chars(text.data(), text.data() + text.size(), value);

    if (result.ec != std::errc{} ||
        result.ptr != text.data() + text.size())
    {
        return std::nullopt;
    }

    return value;
}

// Strict decimal number with an optional fraction and exponent, used only to
// accept ffprobe seconds values. The original text remains authoritative for
// exact conversion; this helper exists for ranges and sanity checks.
inline std::optional<double> parseFiniteDouble(std::string_view text)
{
    if (text.empty())
    {
        return std::nullopt;
    }

    double value = 0.0;
    const auto result =
        std::from_chars(text.data(), text.data() + text.size(), value,
                        std::chars_format::general);

    if (result.ec != std::errc{} ||
        result.ptr != text.data() + text.size() || value != value)
    {
        return std::nullopt;
    }

    return value;
}

} // namespace keymist::media::probe::detail
