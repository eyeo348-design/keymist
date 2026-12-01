#pragma once

#include "keymist/core/logging/LogConfig.h"
#include "keymist/core/logging/LogLevel.h"
#include "keymist/core/logging/LogRecord.h"

#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <source_location>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>

namespace keymist::core::logging
{

namespace detail
{

// Implemented in Logger.cpp. Writes a fixed diagnostic to stderr without going
// through the logger, so a failure inside the logging path cannot recurse.
void reportInternalFailure() noexcept;

// Reused per-thread formatting buffer. Implemented in Logger.cpp.
std::string &threadLocalBuffer();

inline void appendValue(std::string &out, std::string_view value)
{
    out.append(value);
}

inline void appendValue(std::string &out, const std::string &value)
{
    out.append(value);
}

inline void appendValue(std::string &out, const char *value)
{
    out.append(value != nullptr ? value : "(null)");
}

template <std::size_t N> void appendValue(std::string &out, const char (&value)[N])
{
    out.append(value, N - 1);
}

inline void appendValue(std::string &out, char value)
{
    out.push_back(value);
}

inline void appendValue(std::string &out, bool value)
{
    out.append(value ? "true" : "false");
}

inline void appendValue(std::string &out, std::nullptr_t)
{
    out.append("nullptr");
}

inline void appendValue(std::string &out, const std::filesystem::path &value)
{
    out.append(value.string());
}

template <std::integral T>
    requires(!std::same_as<T, bool> && !std::same_as<T, char>)
void appendValue(std::string &out, T value)
{
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);

    if (result.ec == std::errc{})
    {
        out.append(buffer, static_cast<std::size_t>(result.ptr - buffer));
    }
    else
    {
        out.append("<number>");
    }
}

template <std::floating_point T> void appendValue(std::string &out, T value)
{
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value,
                                      std::chars_format::general);

    if (result.ec == std::errc{})
    {
        out.append(buffer, static_cast<std::size_t>(result.ptr - buffer));
    }
    else
    {
        out.append("<number>");
    }
}

template <typename T>
    requires std::is_pointer_v<T> &&
             (!std::same_as<std::remove_cv_t<std::remove_pointer_t<T>>, char>)
void appendValue(std::string &out, T value)
{
    if (value == nullptr)
    {
        out.append("nullptr");
        return;
    }

    char buffer[2 + 2 * sizeof(std::uintptr_t)];
    buffer[0] = '0';
    buffer[1] = 'x';

    const auto result =
        std::to_chars(buffer + 2, buffer + sizeof(buffer),
                      reinterpret_cast<std::uintptr_t>(value), 16);

    if (result.ec == std::errc{})
    {
        out.append(buffer, static_cast<std::size_t>(result.ptr - buffer));
    }
    else
    {
        out.append("<pointer>");
    }
}

template <std::size_t I = 0, typename Tuple>
void appendTupleElement(std::string &out, const Tuple &values, std::size_t index)
{
    if constexpr (I < std::tuple_size_v<Tuple>)
    {
        if (I == index)
        {
            appendValue(out, std::get<I>(values));
        }
        else
        {
            appendTupleElement<I + 1>(out, values, index);
        }
    }
}

// Minimal type-safe formatter. It supports `{}` placeholders and `{{`/`}}`
// escapes. It deliberately does not depend on std::format, which is not
// available on every supported toolchain.
template <typename... Args>
void formatMessage(std::string &out, std::string_view format, const Args &...args)
{
    const auto values = std::tie(args...);
    std::size_t argIndex = 0;
    std::size_t i = 0;

    while (i < format.size())
    {
        const char current = format[i];

        if (current == '{' && i + 1 < format.size())
        {
            if (format[i + 1] == '{')
            {
                out.push_back('{');
                i += 2;
                continue;
            }

            if (format[i + 1] == '}')
            {
                if (argIndex < sizeof...(Args))
                {
                    appendTupleElement(out, values, argIndex);
                    ++argIndex;
                }
                else
                {
                    out.append("<missing argument>");
                }

                i += 2;
                continue;
            }
        }

        if (current == '}' && i + 1 < format.size() && format[i + 1] == '}')
        {
            out.push_back('}');
            i += 2;
            continue;
        }

        out.push_back(current);
        ++i;
    }

    if (argIndex < sizeof...(Args))
    {
        out.append(" [extra arguments: ");

        bool first = true;
        for (; argIndex < sizeof...(Args); ++argIndex)
        {
            if (!first)
            {
                out.push_back(' ');
            }

            appendTupleElement(out, values, argIndex);
            first = false;
        }

        out.push_back(']');
    }
}

} // namespace detail

// Process-wide logging facade. The logger is thread-safe and independent of Qt.
// It writes to the console and to a rotating file, and it never throws through
// the logging API.
class Logger final
{
public:
    static Logger &instance() noexcept;

    Logger(const Logger &) = delete;
    Logger &operator=(const Logger &) = delete;
    Logger(Logger &&) = delete;
    Logger &operator=(Logger &&) = delete;

    ~Logger();

    // Applies `config` and opens the log file if requested. Returns false when
    // file logging could not be started; console logging is still active and a
    // diagnostic is written to stderr. Safe to call again to reconfigure.
    [[nodiscard]] bool initialize(const LogConfig &config) noexcept;

    // Flushes and closes the file. Console logging remains available.
    void shutdown() noexcept;

    // Changes the minimum level without reopening the file. Thread-safe.
    void setMinimumLevel(LogLevel level) noexcept;
    [[nodiscard]] LogLevel minimumLevel() const noexcept;

    // Cheap check used by the macros to avoid evaluating disabled messages.
    [[nodiscard]] bool isEnabled(LogLevel level) const noexcept;

    [[nodiscard]] bool isInitialized() const noexcept;
    [[nodiscard]] bool isConsoleEnabled() const noexcept;
    [[nodiscard]] bool isFileEnabled() const noexcept;

    // Formatted entry point. Prefer the KEYMIST_LOG_* macros, which supply the
    // caller's source location automatically.
    template <typename... Args>
    void log(LogLevel level, const std::source_location &location,
             std::string_view format, const Args &...args) noexcept
    {
        logWithCategory(level, {}, location, format, args...);
    }

    // Formatted entry point with an explicit module or category name.
    template <typename... Args>
    void log(LogLevel level, std::string_view category,
             const std::source_location &location, std::string_view format,
             const Args &...args) noexcept
    {
        logWithCategory(level, category, location, format, args...);
    }

    // Writes a message with source information supplied by the caller. Intended
    // for adapters such as the Qt message handler, which already know the
    // original file, function, and line.
    void log(LogLevel level, std::string_view category, std::string_view message,
             std::string_view file, std::string_view function,
             std::uint_least32_t line) noexcept;

    // Record-level entry point. The record's string views must stay valid for
    // the duration of this call.
    void write(const LogRecord &record) noexcept;

private:
    Logger() noexcept;

    template <typename... Args>
    void logWithCategory(LogLevel level, std::string_view category,
                         const std::source_location &location,
                         std::string_view format, const Args &...args) noexcept
    {
        if (!isEnabled(level))
        {
            return;
        }

        try
        {
            std::string &buffer = detail::threadLocalBuffer();
            buffer.clear();
            detail::formatMessage(buffer, format, args...);
            logMessage(level, category, location, buffer);
        }
        catch (...)
        {
            detail::reportInternalFailure();
        }
    }

    void logMessage(LogLevel level, std::string_view category,
                    const std::source_location &location,
                    std::string_view message) noexcept;

    struct Impl;

    // The implementation lives in static storage, so creating the logger never
    // allocates and cannot throw through instance().
    static Impl &sharedImpl() noexcept;

    Impl *impl_;
};

} // namespace keymist::core::logging

// The macro checks the level before evaluating the format arguments, so a
// disabled message costs only one atomic load and no formatting.
#define KEYMIST_LOG_IMPL(level, ...)                                             \
    do                                                                           \
    {                                                                            \
        if (auto &keymist_logger_ = ::keymist::core::logging::Logger::instance(); \
            keymist_logger_.isEnabled(level))                                    \
        {                                                                        \
            keymist_logger_.log(level, ::std::source_location::current(),         \
                                __VA_ARGS__);                                    \
        }                                                                        \
    } while (false)

#define KEYMIST_LOG_TRACE(...)                                                   \
    KEYMIST_LOG_IMPL(::keymist::core::logging::LogLevel::Trace, __VA_ARGS__)
#define KEYMIST_LOG_DEBUG(...)                                                   \
    KEYMIST_LOG_IMPL(::keymist::core::logging::LogLevel::Debug, __VA_ARGS__)
#define KEYMIST_LOG_INFO(...)                                                    \
    KEYMIST_LOG_IMPL(::keymist::core::logging::LogLevel::Info, __VA_ARGS__)
#define KEYMIST_LOG_WARN(...)                                                    \
    KEYMIST_LOG_IMPL(::keymist::core::logging::LogLevel::Warn, __VA_ARGS__)
#define KEYMIST_LOG_ERROR(...)                                                   \
    KEYMIST_LOG_IMPL(::keymist::core::logging::LogLevel::Error, __VA_ARGS__)
#define KEYMIST_LOG_CRITICAL(...)                                                \
    KEYMIST_LOG_IMPL(::keymist::core::logging::LogLevel::Critical, __VA_ARGS__)
