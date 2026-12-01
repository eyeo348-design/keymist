#pragma once

#include <filesystem>

namespace keymist
{

// Per-user runtime locations. The application never writes into the source
// tree or the installation directory.
//
// The paths are resolved once during startup. Directories are created only when
// the application actually needs them; today only the log directory is required
// immediately.
struct ApplicationPaths
{
    // Persistent application data. On Windows this is under the local
    // application data directory; on Linux it follows the XDG data convention.
    std::filesystem::path dataDirectory;

    // User configuration. Kept separate from data so settings can be backed up
    // or reset independently.
    std::filesystem::path configDirectory;

    // Regenerable cache data. Safe to delete while the application is closed.
    std::filesystem::path cacheDirectory;

    // Log files, a subdirectory of dataDirectory.
    std::filesystem::path logsDirectory;
};

// Resolves the paths through QStandardPaths. An empty path means the platform
// could not provide a writable location; the caller must handle that as a
// startup failure rather than guessing.
[[nodiscard]] ApplicationPaths resolveApplicationPaths();

} // namespace keymist
