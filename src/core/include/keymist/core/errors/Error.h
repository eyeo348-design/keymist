#pragma once

#include "keymist/core/errors/ErrorCategory.h"
#include "keymist/core/errors/ErrorCode.h"

#include <source_location>
#include <string>
#include <string_view>

namespace keymist::core::errors
{

// How an operation failed, independent of the specific code. Callers use this
// to decide whether to retry, continue, ask the user, or shut down.
enum class ErrorSeverity : int
{
    // Expected and recoverable: the caller can continue or offer a choice.
    Recoverable = 0,

    // The operation cannot complete and continuing would be misleading.
    Unrecoverable = 1,

    // The user or a policy deliberately stopped the operation. This is not a
    // malfunction.
    Cancelled = 2,

    // A broken invariant or unexpected internal failure. Diagnostics are
    // important; the application boundary decides whether to shut down.
    Internal = 3,
};

constexpr std::string_view toString(ErrorSeverity severity) noexcept
{
    switch (severity)
    {
    case ErrorSeverity::Recoverable:
        return "Recoverable";
    case ErrorSeverity::Unrecoverable:
        return "Unrecoverable";
    case ErrorSeverity::Cancelled:
        return "Cancelled";
    case ErrorSeverity::Internal:
        return "Internal";
    }

    return "UnknownErrorSeverity";
}

// A single error value. It is cheap to copy and move, and it carries only the
// information needed to identify, explain, and propagate a failure.
//
// Constructing an Error never logs. Callers inspect it and decide what to do;
// reporting is a separate, explicit action (see ErrorHandler.h). This keeps
// errors silent while they travel through modules and avoids duplicate log
// entries.
class Error
{
public:
    Error(ErrorCode code, ErrorCategory category, ErrorSeverity severity,
          std::string message,
          std::source_location location = std::source_location::current());

    Error(const Error &) = default;
    Error(Error &&) noexcept = default;
    Error &operator=(const Error &) = default;
    Error &operator=(Error &&) noexcept = default;
    ~Error() = default;

    [[nodiscard]] ErrorCode code() const noexcept
    {
        return code_;
    }

    [[nodiscard]] ErrorCategory category() const noexcept
    {
        return category_;
    }

    [[nodiscard]] ErrorSeverity severity() const noexcept
    {
        return severity_;
    }

    // Short human-readable summary. This is technical text for logs and
    // diagnostics, not a localized user-facing message.
    [[nodiscard]] std::string_view message() const noexcept
    {
        return message_;
    }

    // Optional longer explanation, often including platform or third-party
    // details.
    [[nodiscard]] std::string_view detail() const noexcept
    {
        return detail_;
    }

    // Optional name of the module that first produced the error.
    [[nodiscard]] std::string_view module() const noexcept
    {
        return module_;
    }

    // Optional accumulated context added as the error crossed module
    // boundaries. Entries are separated by "; ".
    [[nodiscard]] std::string_view context() const noexcept
    {
        return context_;
    }

    [[nodiscard]] const std::source_location &location() const noexcept
    {
        return location_;
    }

    [[nodiscard]] bool hasDetail() const noexcept
    {
        return !detail_.empty();
    }

    [[nodiscard]] bool hasModule() const noexcept
    {
        return !module_.empty();
    }

    [[nodiscard]] bool hasContext() const noexcept
    {
        return !context_.empty();
    }

    [[nodiscard]] bool isRecoverable() const noexcept
    {
        return severity_ == ErrorSeverity::Recoverable;
    }

    [[nodiscard]] bool isCancelled() const noexcept
    {
        return severity_ == ErrorSeverity::Cancelled;
    }

    [[nodiscard]] bool isInternal() const noexcept
    {
        return severity_ == ErrorSeverity::Internal;
    }

    // Returns a copy with the detailed explanation replaced. The original is
    // unchanged, so an error can be annotated without mutating a shared value.
    [[nodiscard]] Error withDetail(std::string detail) const;

    // Returns a copy with the originating module set. An existing module is
    // preserved, because the first producer knows where the root cause lives.
    [[nodiscard]] Error withModule(std::string_view module) const;

    // Returns a copy with an extra context entry appended. Use this when an
    // error crosses a module boundary; the original code, category, and
    // severity are preserved.
    [[nodiscard]] Error withContext(std::string_view context) const;

    // Technical one-line rendering for logs and diagnostics. It is not meant
    // to be shown directly to users.
    [[nodiscard]] std::string format() const;

private:
    ErrorCode code_;
    ErrorCategory category_;
    ErrorSeverity severity_;
    std::string message_;
    std::string detail_;
    std::string module_;
    std::string context_;
    std::source_location location_;
};

// Factory helpers. The default source location is captured at the call site,
// so the error records where it was actually created.
[[nodiscard]] Error
makeError(ErrorCode code, std::string message,
          std::source_location location = std::source_location::current());

[[nodiscard]] Error
makeError(ErrorCode code, ErrorCategory category, std::string message,
          std::source_location location = std::source_location::current());

[[nodiscard]] Error
makeError(ErrorCode code, ErrorCategory category, ErrorSeverity severity,
          std::string message,
          std::source_location location = std::source_location::current());

// The category and severity normally implied by a code. Callers may override
// them when the surrounding module has better information.
[[nodiscard]] ErrorCategory defaultCategoryFor(ErrorCode code) noexcept;
[[nodiscard]] ErrorSeverity defaultSeverityFor(ErrorCode code) noexcept;

} // namespace keymist::core::errors
