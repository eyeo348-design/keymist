#pragma once

#include "keymist/core/logging/LogLevel.h"

#include <chrono>
#include <cstdint>
#include <string_view>
#include <thread>

namespace keymist::core::logging
{

// A single log entry. The string views are only valid for the duration of the
// synchronous logging call; the logger formats and writes the record before
// returning. This keeps the common path allocation-free for callers.
struct LogRecord
{
    std::chrono::system_clock::time_point timestamp{};
    LogLevel level = LogLevel::Info;
    std::string_view message{};
    std::string_view category{};
    std::string_view file{};
    std::string_view function{};
    std::uint_least32_t line = 0;
    std::thread::id threadId{};
};

} // namespace keymist::core::logging
