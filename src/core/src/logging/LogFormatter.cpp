#include "LogFormatter.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <functional>
#include <string_view>
#include <system_error>
#include <thread>

namespace keymist::core::logging::detail
{

namespace
{

void appendTimestamp(std::string &out,
                     std::chrono::system_clock::time_point timestamp)
{
    const auto seconds = std::chrono::system_clock::to_time_t(timestamp);
    std::tm local{};

#if defined(_WIN32)
    const bool converted = ::localtime_s(&local, &seconds) == 0;
#else
    const bool converted = ::localtime_r(&seconds, &local) != nullptr;
#endif

    if (!converted)
    {
        out.append("0000-00-00 00:00:00.000");
        return;
    }

    const auto millis =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            timestamp.time_since_epoch())
            .count() %
        1000;

    char buffer[32];
    const int written = std::snprintf(
        buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d.%03lld",
        local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour,
        local.tm_min, local.tm_sec, static_cast<long long>(millis));

    if (written > 0)
    {
        out.append(buffer, static_cast<std::size_t>(written));
    }
}

void appendThreadId(std::string &out, std::thread::id id)
{
    const auto value = std::hash<std::thread::id>{}(id);

    char buffer[2 + 2 * sizeof(value)];
    buffer[0] = '0';
    buffer[1] = 'x';

    const auto result =
        std::to_chars(buffer + 2, buffer + sizeof(buffer), value, 16);

    if (result.ec == std::errc{})
    {
        out.append(buffer, static_cast<std::size_t>(result.ptr - buffer));
    }
    else
    {
        out.push_back('0');
    }
}

void appendUnsigned(std::string &out, std::uint_least32_t value)
{
    char buffer[16];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);

    if (result.ec == std::errc{})
    {
        out.append(buffer, static_cast<std::size_t>(result.ptr - buffer));
    }
    else
    {
        out.push_back('?');
    }
}

std::string_view basename(std::string_view path)
{
    const auto position = path.find_last_of("/\\");

    return position == std::string_view::npos ? path
                                              : path.substr(position + 1);
}

const char *colorFor(LogLevel level) noexcept
{
    switch (level)
    {
    case LogLevel::Trace:
        return "\x1b[90m";
    case LogLevel::Debug:
        return "\x1b[36m";
    case LogLevel::Info:
        return "\x1b[32m";
    case LogLevel::Warn:
        return "\x1b[33m";
    case LogLevel::Error:
        return "\x1b[31m";
    case LogLevel::Critical:
        return "\x1b[1;31m";
    }

    return "";
}

void appendCategory(std::string &out, std::string_view category)
{
    if (!category.empty())
    {
        out.append(" [");
        out.append(category);
        out.append("]");
    }
}

} // namespace

void formatConsole(const LogRecord &record, bool colors, std::string &out)
{
    appendTimestamp(out, record.timestamp);
    out.append(" [");

    if (colors)
    {
        out.append(colorFor(record.level));
    }

    out.append(toString(record.level));

    if (colors)
    {
        out.append("\x1b[0m");
    }

    out.append("]");
    appendCategory(out, record.category);
    out.push_back(' ');
    out.append(record.message);

    if (!record.file.empty())
    {
        out.append(" (");
        out.append(basename(record.file));
        out.push_back(':');
        appendUnsigned(out, record.line);
        out.append(")");
    }

    out.push_back('\n');
}

void formatFile(const LogRecord &record, std::string &out)
{
    appendTimestamp(out, record.timestamp);
    out.append(" [");
    out.append(toString(record.level));
    out.append("] [tid=");
    appendThreadId(out, record.threadId);
    out.append("]");
    appendCategory(out, record.category);
    out.push_back(' ');
    out.append(record.message);

    if (!record.file.empty())
    {
        out.append(" (");
        out.append(record.file);
        out.push_back(':');
        appendUnsigned(out, record.line);

        if (!record.function.empty())
        {
            out.append(" in ");
            out.append(record.function);
        }

        out.append(")");
    }

    out.push_back('\n');
}

} // namespace keymist::core::logging::detail
