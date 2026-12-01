#pragma once

#include "keymist/core/errors/Error.h"
#include "keymist/core/logging/LogLevel.h"

#include <exception>
#include <string_view>

namespace keymist::core::errors
{

// The logger level used when an error of this severity is reported.
[[nodiscard]] logging::LogLevel logLevelFor(ErrorSeverity severity) noexcept;

// Reports an error through the central logger exactly once.
//
// Call this at the layer that handles the error and decides the outcome, not at
// every propagation step. Creating an Error or adding context never logs. If
// the logger has not been initialized (for example, during very early startup),
// the message is written to stderr so diagnostics are not lost.
//
// Never throws and never recurses into the error system.
void report(const Error &error) noexcept;

// Reports an error with an extra context entry. The original Error is not
// modified. Use this when the handling layer wants to record why it gave up.
void report(const Error &error, std::string_view context) noexcept;

// Converts an exception into an Error without logging it. A std::exception's
// what() text is preserved in the message; any other exception becomes an
// InternalFailure. Never throws.
[[nodiscard]] Error
fromException(std::exception_ptr exception = std::current_exception()) noexcept;

[[nodiscard]] Error fromException(const std::exception &exception) noexcept;

// Converts and reports the current exception, returning the Error so the
// caller can inspect or propagate it. Intended for catch blocks at boundaries.
[[nodiscard]] Error
reportCurrentException(std::string_view context = {}) noexcept;

} // namespace keymist::core::errors
