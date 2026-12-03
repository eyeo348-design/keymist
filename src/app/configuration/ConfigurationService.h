#pragma once

#include "application/ApplicationPaths.h"
#include "keymist/core/errors/Result.h"

#include <QByteArray>

#include <filesystem>
#include <memory>
#include <vector>

class QSettings;

namespace keymist::configuration
{

// Current on-disk schema version. Increment this when the meaning or encoding
// of an existing setting changes, and add a matching step in
// ConfigurationService::migrate().
inline constexpr int kCurrentSchemaVersion = 1;

inline constexpr int kDefaultRecentProjectsLimit = 10;
inline constexpr int kMinRecentProjectsLimit = 1;
inline constexpr int kMaxRecentProjectsLimit = 50;

inline constexpr bool kDefaultRestoreWindowGeometry = true;

// A complete snapshot of the settings a user can edit in the application
// settings dialog. Internal schema state and the opaque window-geometry payload
// are deliberately excluded.
struct ApplicationSettingsValues
{
    bool restoreWindowGeometry = kDefaultRestoreWindowGeometry;
    int recentProjectsLimit = kDefaultRecentProjectsLimit;

    [[nodiscard]] bool
    operator==(const ApplicationSettingsValues &) const noexcept = default;
};

// Owns the persistent application settings for one process.
//
// The service is a small, typed layer over a single QSettings object backed by
// an INI file. It is created and used on the GUI thread; it is not thread-safe
// and must not be shared between threads.
//
// load() reads the file and falls back to documented defaults for missing or
// invalid values. save() writes pending changes. The application calls save()
// during shutdown; there is no background writer and no continuous disk access
// while the user interacts with the window.
class ConfigurationService final
{
public:
    // `settingsFile` is the complete path of the INI file. Tests pass a path
    // under a temporary directory; the application passes
    // configurationFilePath(ApplicationPaths).
    explicit ConfigurationService(std::filesystem::path settingsFile);
    ~ConfigurationService();

    ConfigurationService(const ConfigurationService &) = delete;
    ConfigurationService &operator=(const ConfigurationService &) = delete;
    ConfigurationService(ConfigurationService &&) = delete;
    ConfigurationService &operator=(ConfigurationService &&) = delete;

    // Reads the settings file. A missing file is a normal first launch and
    // succeeds with defaults. A read or format failure leaves the service
    // read-only so a damaged file is not overwritten.
    [[nodiscard]] core::errors::Result<void> load();

    // Writes pending changes and synchronizes them to disk. Returns success
    // without writing when nothing changed or when the service is read-only.
    [[nodiscard]] core::errors::Result<void> save();

    [[nodiscard]] bool isLoaded() const noexcept;
    [[nodiscard]] bool isReadOnly() const noexcept;
    [[nodiscard]] bool hasPendingChanges() const noexcept;
    [[nodiscard]] int schemaVersion() const noexcept;
    [[nodiscard]] const std::filesystem::path &settingsFile() const noexcept;

    // Opaque QMainWindow::saveGeometry() data. The UI integration layer owns
    // the decision to restore it; the configuration service only stores it.
    [[nodiscard]] const QByteArray &mainWindowGeometry() const noexcept;
    void setMainWindowGeometry(const QByteArray &geometry);

    // When false, the application neither restores nor saves the main-window
    // geometry. The stored geometry is kept so re-enabling the preference can
    // restore the last saved layout.
    [[nodiscard]] bool restoreWindowGeometry() const noexcept;

    // Recent project paths, most recent first. The list is a data facility
    // only: it does not load projects, check that files still exist, or delete
    // anything.
    [[nodiscard]] const std::vector<std::filesystem::path> &
    recentProjects() const noexcept;
    [[nodiscard]] int recentProjectsLimit() const noexcept;

    // Clamps the limit to the supported range. Truncates the list when the new
    // limit is smaller.
    void setRecentProjectsLimit(int limit);

    // Applies a complete user-editable settings snapshot and writes it to disk.
    // Validation or persistence failures leave the service values unchanged, so
    // a failed dialog apply does not leak unsaved state. The recent-projects
    // list is cleared only when the write succeeds.
    [[nodiscard]] core::errors::Result<void>
    applySettings(const ApplicationSettingsValues &values,
                  bool clearRecentProjects);

    // Normalizes the path, removes any duplicate entry, and moves the path to
    // the front. Returns true when the stored list changed.
    [[nodiscard]] bool addRecentProject(const std::filesystem::path &path);

    // Removes a matching entry. Never deletes the project file itself.
    [[nodiscard]] bool removeRecentProject(const std::filesystem::path &path);

    // Clears the list. Returns true when it was not already empty.
    [[nodiscard]] bool clearRecentProjects();

private:
    [[nodiscard]] core::errors::Result<void> migrate(int fromVersion);
    void resetToDefaults();
    void truncateRecentProjects();
    [[nodiscard]] static std::filesystem::path
    normalizePath(const std::filesystem::path &path);

    std::filesystem::path settingsFile_;
    std::unique_ptr<QSettings> settings_;
    int schemaVersion_ = kCurrentSchemaVersion;
    QByteArray mainWindowGeometry_;
    std::vector<std::filesystem::path> recentProjects_;
    int recentProjectsLimit_ = kDefaultRecentProjectsLimit;
    bool restoreWindowGeometry_ = kDefaultRestoreWindowGeometry;
    bool loaded_ = false;
    bool readOnly_ = false;
    bool dirty_ = false;
};

// The application settings file inside the resolved per-user configuration
// directory. Returns an empty path when no configuration directory is
// available.
[[nodiscard]] std::filesystem::path
configurationFilePath(const ApplicationPaths &paths);

} // namespace keymist::configuration
