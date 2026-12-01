#pragma once

#include "keymist/core/logging/LogLevel.h"

#include <cstddef>
#include <filesystem>
#include <string>

namespace keymist::core::logging
{

inline constexpr std::size_t kDefaultMaxLogFileSizeBytes = 5 * 1024 * 1024;
inline constexpr std::size_t kDefaultMaxArchivedLogFiles = 3;
inline constexpr std::size_t kMinLogFileSizeBytes = 512;
inline constexpr std::size_t kMaxArchivedLogFilesLimit = 100;

// Runtime configuration for the logging system.
//
// `logDirectory` must be a writable directory when `fileEnabled` is true. The
// application is responsible for choosing a platform-appropriate location; the
// core logger never guesses a location or writes into the source tree.
struct LogConfig
{
    LogLevel minimumLevel = kDefaultLogLevel;
    bool consoleEnabled = true;
    bool fileEnabled = true;
    bool colorsEnabled = true;
    std::size_t maxFileSizeBytes = kDefaultMaxLogFileSizeBytes;
    std::size_t maxArchivedFiles = kDefaultMaxArchivedLogFiles;
    std::filesystem::path logDirectory{};
    std::string logFileName = "keymist.log";

    // Returns a copy with out-of-range values replaced by safe defaults and the
    // file name reduced to a single path component. This keeps a bad
    // configuration from escaping the configured directory.
    [[nodiscard]] LogConfig sanitized() const;
};

} // namespace keymist::core::logging
