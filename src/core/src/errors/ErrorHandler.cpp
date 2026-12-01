#include "keymist/core/errors/ErrorHandler.h"

#include "keymist/core/logging/Logger.h"

#include <cstdio>
#include <exception>
#include <string>
#include <string_view>

namespace keymist::core::errors
{

namespace
{

// Used only when the logger is unavailable or formatting fails. This bypasses
// the logger entirely so a failure inside reporting cannot recurse.
void writeFallback(std::string_view text) noexcept
{
    std::fwrite(text.data(), 1, text.size(), stderr);
    std::fputc('\n', stderr);
    std::fflush(stderr);
}

} // namespace

logging::LogLevel logLevelFor(ErrorSeverity severity) noexcept
{
    switch (severity)
    {
    case ErrorSeverity::Recoverable:
        return logging::LogLevel::Warn;
    case ErrorSeverity::Unrecoverable:
        return logging::LogLevel::Error;
    case ErrorSeverity::Cancelled:
        return logging::LogLevel::Info;
    case ErrorSeverity::Internal:
        return logging::LogLevel::Critical;
    }

    return logging::LogLevel::Error;
}

void report(const Error &error) noexcept
{
    try
    {
        const std::string message = error.format();
        auto &logger = logging::Logger::instance();

        // During very early startup the logger may not exist yet. Do not lose
        // the diagnostic just because the sink is not ready.
        if (!logger.isInitialized())
        {
            writeFallback(message);
            return;
        }

        const logging::LogLevel level = logLevelFor(error.severity());

        if (!logger.isEnabled(level))
        {
            return;
        }

        logger.log(level, "error", message, error.location().file_name(),
                   error.location().function_name(), error.location().line());
    }
    catch (...)
    {
        writeFallback("Keymist error handling: failed to report an error");
    }
}

void report(const Error &error, std::string_view context) noexcept
{
    if (context.empty())
    {
        report(error);
        return;
    }

    try
    {
        report(error.withContext(context));
    }
    catch (...)
    {
        // Adding context must never prevent the original error from being
        // reported.
        report(error);
    }
}

Error fromException(std::exception_ptr exception) noexcept
{
    if (!exception)
    {
        return makeError(ErrorCode::InternalFailure, ErrorCategory::Internal,
                         ErrorSeverity::Internal, "Unknown exception");
    }

    try
    {
        std::rethrow_exception(exception);
    }
    catch (const std::exception &known)
    {
        return fromException(known);
    }
    catch (...)
    {
        return makeError(ErrorCode::InternalFailure, ErrorCategory::Internal,
                         ErrorSeverity::Internal, "Unknown exception");
    }
}

Error fromException(const std::exception &exception) noexcept
{
    try
    {
        const char *what = exception.what();
        const bool hasMessage = what != nullptr && what[0] != '\0';

        return makeError(ErrorCode::InternalFailure, ErrorCategory::Internal,
                         ErrorSeverity::Internal,
                         hasMessage ? std::string(what)
                                    : std::string("Unhandled exception"));
    }
    catch (...)
    {
        return makeError(ErrorCode::InternalFailure, ErrorCategory::Internal,
                         ErrorSeverity::Internal, "Unhandled exception");
    }
}

Error reportCurrentException(std::string_view context) noexcept
{
    Error error = fromException(std::current_exception());

    if (!context.empty())
    {
        try
        {
            error = error.withContext(context);
        }
        catch (...)
        {
            // Keep the original error if adding context fails.
        }
    }

    report(error);
    return error;
}

} // namespace keymist::core::errors
