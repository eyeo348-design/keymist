#include "keymist/core/logging/Logger.h"

#include "LogFormatter.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>

#if defined(_WIN32)
#    ifndef NOMINMAX
#        define NOMINMAX
#    endif
#    ifndef WIN32_LEAN_AND_MEAN
#        define WIN32_LEAN_AND_MEAN
#    endif
#    include <windows.h>
#    include <io.h>
#else
#    include <unistd.h>
#endif

namespace keymist::core::logging
{

namespace
{

bool consoleSupportsAnsi() noexcept
{
#if defined(_WIN32)
    const HANDLE handle = ::GetStdHandle(STD_ERROR_HANDLE);

    if (handle == nullptr || handle == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    DWORD mode = 0;

    if (::GetConsoleMode(handle, &mode) == 0)
    {
        return false;
    }

    if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0)
    {
        return true;
    }

    return ::SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) !=
           0;
#else
    return ::isatty(::fileno(stderr)) != 0;
#endif
}

bool colorsAreUsable(bool requested) noexcept
{
    if (!requested)
    {
        return false;
    }

    static const bool supported = consoleSupportsAnsi();
    return supported;
}

} // namespace

struct Logger::Impl
{
    mutable std::mutex mutex;
    LogConfig config{};
    std::ofstream file{};
    std::filesystem::path filePath{};
    std::size_t currentFileSize = 0;

    std::atomic<LogLevel> minimumLevel{kDefaultLogLevel};
    std::atomic<bool> initialized{false};
    std::atomic<bool> consoleActive{true};
    std::atomic<bool> fileActive{false};
    std::atomic<bool> colorsActive{true};

    void closeFileLocked() noexcept
    {
        if (file.is_open())
        {
            file.flush();
            file.close();
        }

        currentFileSize = 0;
    }

    bool openFileLocked(std::string &error);
    bool rotateFilesLocked(std::string &error);
    void writeFileLocked(std::string_view line, bool flush);
    void writeConsoleLocked(std::string_view line, LogLevel level);
    void disableFileLocked(std::string_view reason);
    void reportFileProblemLocked(std::string_view reason) noexcept;
};

bool Logger::Impl::openFileLocked(std::string &error)
{
    closeFileLocked();

    if (config.logDirectory.empty())
    {
        error = "file logging is enabled but no log directory is configured";
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(config.logDirectory, ec);

    if (ec)
    {
        error = "cannot create log directory '" + config.logDirectory.string() +
                "': " + ec.message();
        return false;
    }

    filePath = config.logDirectory / config.logFileName;

    if (std::filesystem::exists(filePath, ec) && !ec)
    {
        const auto size = std::filesystem::file_size(filePath, ec);

        if (!ec)
        {
            currentFileSize = static_cast<std::size_t>(size);
        }

        ec.clear();
    }

    if (config.maxFileSizeBytes > 0 &&
        currentFileSize >= config.maxFileSizeBytes)
    {
        if (!rotateFilesLocked(error))
        {
            return false;
        }
    }

    file.open(filePath, std::ios::out | std::ios::app | std::ios::binary);

    if (!file.is_open())
    {
        error = "cannot open log file '" + filePath.string() + "'";
        return false;
    }

    return true;
}

bool Logger::Impl::rotateFilesLocked(std::string &error)
{
    if (file.is_open())
    {
        file.flush();
        file.close();
    }

    std::error_code ec;

    if (config.maxArchivedFiles == 0)
    {
        std::filesystem::remove(filePath, ec);

        if (ec)
        {
            error = "cannot remove log file '" + filePath.string() +
                    "': " + ec.message();
            return false;
        }

        currentFileSize = 0;
        return true;
    }

    const auto oldest = std::filesystem::path(
        filePath.string() + "." + std::to_string(config.maxArchivedFiles));
    std::filesystem::remove(oldest, ec);
    ec.clear();

    for (std::size_t index = config.maxArchivedFiles; index > 1; --index)
    {
        const auto from = std::filesystem::path(
            filePath.string() + "." + std::to_string(index - 1));
        const auto to = std::filesystem::path(filePath.string() + "." +
                                              std::to_string(index));

        if (std::filesystem::exists(from, ec) && !ec)
        {
            ec.clear();
            std::filesystem::rename(from, to, ec);

            if (ec)
            {
                error = "cannot rotate log file '" + from.string() + "' to '" +
                        to.string() + "': " + ec.message();
                return false;
            }
        }

        ec.clear();
    }

    const auto first = std::filesystem::path(filePath.string() + ".1");

    if (std::filesystem::exists(filePath, ec) && !ec)
    {
        ec.clear();
        std::filesystem::rename(filePath, first, ec);

        if (ec)
        {
            error = "cannot archive log file '" + filePath.string() +
                    "': " + ec.message();
            return false;
        }
    }

    currentFileSize = 0;
    return true;
}

void Logger::Impl::writeFileLocked(std::string_view line, bool flush)
{
    if (!file.is_open())
    {
        return;
    }

    if (config.maxFileSizeBytes > 0 && currentFileSize > 0 &&
        currentFileSize + line.size() > config.maxFileSizeBytes)
    {
        std::string rotationError;
        const bool rotated = rotateFilesLocked(rotationError);

        if (!rotated)
        {
            reportFileProblemLocked(rotationError);
        }

        // rotateFilesLocked always closes the stream, so reopen it whether the
        // rename succeeded or not.
        file.open(filePath, std::ios::out | std::ios::app | std::ios::binary);

        if (!file.is_open())
        {
            disableFileLocked(
                rotated
                    ? "cannot reopen the log file after rotation"
                    : "cannot reopen the log file after a rotation failure");
            return;
        }

        currentFileSize = 0;
    }

    file.write(line.data(), static_cast<std::streamsize>(line.size()));

    if (!file)
    {
        disableFileLocked("writing to the log file failed");
        return;
    }

    currentFileSize += line.size();

    if (flush)
    {
        file.flush();

        if (!file)
        {
            disableFileLocked("flushing the log file failed");
        }
    }
}

void Logger::Impl::writeConsoleLocked(std::string_view line, LogLevel level)
{
    std::ostream &stream =
        isAtLeast(level, LogLevel::Warn) ? std::cerr : std::cout;

    stream.write(line.data(), static_cast<std::streamsize>(line.size()));
    stream.flush();
}

void Logger::Impl::reportFileProblemLocked(std::string_view reason) noexcept
{
    if (reason.empty())
    {
        return;
    }

    std::fprintf(stderr, "Keymist logging: %.*s\n",
                 static_cast<int>(reason.size()), reason.data());
    std::fflush(stderr);
}

void Logger::Impl::disableFileLocked(std::string_view reason)
{
    fileActive.store(false, std::memory_order_relaxed);

    if (file.is_open())
    {
        file.close();
    }

    reportFileProblemLocked(reason);
}

Logger::Impl &Logger::sharedImpl() noexcept
{
    static Impl impl;
    return impl;
}

Logger::Logger() noexcept : impl_(&sharedImpl())
{
}

Logger::~Logger()
{
    shutdown();
}

Logger &Logger::instance() noexcept
{
    static Logger logger;
    return logger;
}

bool Logger::initialize(const LogConfig &config) noexcept
{
    try
    {
        std::string error;

        {
            std::lock_guard<std::mutex> lock(impl_->mutex);

            impl_->closeFileLocked();
            impl_->config = config.sanitized();
            impl_->minimumLevel.store(impl_->config.minimumLevel,
                                      std::memory_order_relaxed);
            impl_->consoleActive.store(impl_->config.consoleEnabled,
                                       std::memory_order_relaxed);
            impl_->colorsActive.store(impl_->config.colorsEnabled,
                                      std::memory_order_relaxed);
            impl_->initialized.store(true, std::memory_order_relaxed);

            if (impl_->config.fileEnabled)
            {
                if (impl_->openFileLocked(error))
                {
                    impl_->fileActive.store(true, std::memory_order_relaxed);
                }
                else
                {
                    impl_->fileActive.store(false, std::memory_order_relaxed);
                }
            }
            else
            {
                impl_->fileActive.store(false, std::memory_order_relaxed);
            }
        }

        if (!error.empty())
        {
            std::fprintf(stderr, "Keymist logging: %s\n", error.c_str());
            std::fflush(stderr);
            return false;
        }

        return true;
    }
    catch (...)
    {
        detail::reportInternalFailure();
        return false;
    }
}

void Logger::shutdown() noexcept
{
    try
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->closeFileLocked();
        impl_->fileActive.store(false, std::memory_order_relaxed);
        impl_->initialized.store(false, std::memory_order_relaxed);
    }
    catch (...)
    {
        // A failure while shutting down logging must not terminate the process.
    }
}

void Logger::setMinimumLevel(LogLevel level) noexcept
{
    if (!isValidLogLevel(level))
    {
        level = kDefaultLogLevel;
    }

    impl_->minimumLevel.store(level, std::memory_order_relaxed);
}

LogLevel Logger::minimumLevel() const noexcept
{
    return impl_->minimumLevel.load(std::memory_order_relaxed);
}

bool Logger::isEnabled(LogLevel level) const noexcept
{
    return isAtLeast(level, impl_->minimumLevel.load(std::memory_order_relaxed));
}

bool Logger::isInitialized() const noexcept
{
    return impl_->initialized.load(std::memory_order_relaxed);
}

bool Logger::isConsoleEnabled() const noexcept
{
    return impl_->consoleActive.load(std::memory_order_relaxed);
}

bool Logger::isFileEnabled() const noexcept
{
    return impl_->fileActive.load(std::memory_order_relaxed);
}

void Logger::logMessage(LogLevel level, std::string_view category,
                        const std::source_location &location,
                        std::string_view message) noexcept
{
    LogRecord record;
    record.timestamp = std::chrono::system_clock::now();
    record.level = level;
    record.message = message;
    record.category = category;
    record.file = location.file_name();
    record.function = location.function_name();
    record.line = location.line();
    record.threadId = std::this_thread::get_id();

    write(record);
}

void Logger::log(LogLevel level, std::string_view category,
                 std::string_view message, std::string_view file,
                 std::string_view function, std::uint_least32_t line) noexcept
{
    LogRecord record;
    record.timestamp = std::chrono::system_clock::now();
    record.level = level;
    record.message = message;
    record.category = category;
    record.file = file;
    record.function = function;
    record.line = line;
    record.threadId = std::this_thread::get_id();

    write(record);
}

void Logger::write(const LogRecord &record) noexcept
{
    try
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);

        if (!isEnabled(record.level))
        {
            return;
        }

        std::string line;
        line.reserve(256);

        if (impl_->consoleActive.load(std::memory_order_relaxed))
        {
            const bool colors =
                impl_->colorsActive.load(std::memory_order_relaxed) &&
                colorsAreUsable(true);

            detail::formatConsole(record, colors, line);
            impl_->writeConsoleLocked(line, record.level);
        }

        if (impl_->fileActive.load(std::memory_order_relaxed))
        {
            line.clear();
            detail::formatFile(record, line);
            impl_->writeFileLocked(line, isAtLeast(record.level, LogLevel::Warn));
        }
    }
    catch (...)
    {
        detail::reportInternalFailure();
    }
}

namespace detail
{

void reportInternalFailure() noexcept
{
    static constexpr char kMessage[] =
        "Keymist logging: internal failure while writing a log message\n";

    std::fwrite(kMessage, 1, sizeof(kMessage) - 1, stderr);
    std::fflush(stderr);
}

std::string &threadLocalBuffer()
{
    thread_local std::string buffer;
    buffer.reserve(256);
    return buffer;
}

} // namespace detail

} // namespace keymist::core::logging
