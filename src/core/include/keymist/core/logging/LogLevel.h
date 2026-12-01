#pragma once

#include <string_view>

namespace keymist::core::logging
{

// Severity levels, ordered from most verbose to most severe. The numeric order
// is meaningful: a record is emitted when its level is greater than or equal to
// the configured minimum level.
enum class LogLevel : int
{
    Trace = 0,
    Debug = 1,
    Info = 2,
    Warn = 3,
    Error = 4,
    Critical = 5,
};

inline constexpr LogLevel kDefaultLogLevel = LogLevel::Info;

// Stable, human-readable label used in console and file output. The label is
// intentionally independent of the enum spelling so output stays consistent.
constexpr std::string_view toString(LogLevel level) noexcept
{
    switch (level)
    {
    case LogLevel::Trace:
        return "TRACE";
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warn:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    case LogLevel::Critical:
        return "CRITICAL";
    }

    return "UNKNOWN";
}

constexpr bool isAtLeast(LogLevel value, LogLevel minimum) noexcept
{
    return static_cast<int>(value) >= static_cast<int>(minimum);
}

constexpr bool isValidLogLevel(LogLevel level) noexcept
{
    return isAtLeast(level, LogLevel::Trace) && isAtLeast(LogLevel::Critical, level);
}

} // namespace keymist::core::logging
