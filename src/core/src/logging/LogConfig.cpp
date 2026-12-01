#include "keymist/core/logging/LogConfig.h"

namespace keymist::core::logging
{

LogConfig LogConfig::sanitized() const
{
    LogConfig result = *this;

    if (!isValidLogLevel(result.minimumLevel))
    {
        result.minimumLevel = kDefaultLogLevel;
    }

    // Zero or absurdly small sizes would rotate on almost every line. Treat
    // them as an invalid configuration and fall back to the default.
    if (result.maxFileSizeBytes < kMinLogFileSizeBytes)
    {
        result.maxFileSizeBytes = kDefaultMaxLogFileSizeBytes;
    }

    if (result.maxArchivedFiles > kMaxArchivedLogFilesLimit)
    {
        result.maxArchivedFiles = kMaxArchivedLogFilesLimit;
    }

    if (result.logFileName.empty())
    {
        result.logFileName = "keymist.log";
    }
    else
    {
        // Keep the log inside the configured directory even if the caller
        // supplies a relative or absolute path.
        result.logFileName =
            std::filesystem::path(result.logFileName).filename().string();

        if (result.logFileName.empty() || result.logFileName == "." ||
            result.logFileName == "..")
        {
            result.logFileName = "keymist.log";
        }
    }

    return result;
}

} // namespace keymist::core::logging
