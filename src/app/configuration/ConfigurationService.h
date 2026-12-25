#pragma once

#include "application/ApplicationPaths.h"
#include "keymist/application/ApplicationSettings.h"
#include "keymist/core/errors/Result.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace keymist::configuration
{

// Compatibility aliases for the settings value model. The canonical definitions
// live in the Qt-free application layer (keymist/application/ApplicationSettings.h).
using application::ApplicationSettingsValues;

inline constexpr int kCurrentSchemaVersion =
    application::kCurrentSchemaVersion;
inline constexpr int kDefaultRecentProjectsLimit =
    application::kDefaultRecentProjectsLimit;
inline constexpr int kMinRecentProjectsLimit =
    application::kMinRecentProjectsLimit;
inline constexpr int kMaxRecentProjectsLimit =
    application::kMaxRecentProjectsLimit;
inline constexpr bool kDefaultRestoreWindowGeometry =
    application::kDefaultRestoreWindowGeometry;

// Owns the persistent application settings for one process.
//
// This is the infrastructure adapter for the Qt-free
// application::ApplicationSettingsGateway contract. It is a small typed layer
// over a single QSettings object backed by an INI file; the public header
// exposes no Qt types and the QSettings backend is private to the
// implementation. It is created and used on the GUI thread; it is not
// thread-safe and must not be shared between threads.
//
// load() reads the file and falls back to documented defaults for missing or
// invalid values. save() writes pending changes. The application calls save()
// during shutdown; there is no background writer and no continuous disk access
// while the user interacts with the window.
class ConfigurationService final
    : public application::ApplicationSettingsGateway
{
public:
    // `settingsFile` is the complete path of the INI file. Tests pass a path
    // under a temporary directory; the application passes
    // configurationFilePath(ApplicationPaths).
    explicit ConfigurationService(std::filesystem::path settingsFile);
    ~ConfigurationService() override;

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
    [[nodiscard]] bool isReadOnly() const noexcept override;
    [[nodiscard]] bool hasPendingChanges() const noexcept;
    [[nodiscard]] int schemaVersion() const noexcept;
    [[nodiscard]] const std::filesystem::path &settingsFile() const noexcept;

    // Opaque platform window-geometry bytes (produced by
    // QMainWindow::saveGeometry()). The UI/Presentation adapter converts the
    // Qt QByteArray representation at the boundary; the configuration service
    // only stores Qt-free bytes.
    [[nodiscard]] const std::string &mainWindowGeometry() const noexcept;
    void setMainWindowGeometry(std::string geometry);

    // Opaque platform workspace-layout bytes (produced by
    // QMainWindow::saveState()) and the layout format version that produced
    // them. The presentation layer validates the version and falls back to its
    // default layout when the stored state is invalid or incompatible.
    [[nodiscard]] bool hasWorkspaceLayout() const noexcept;
    [[nodiscard]] const std::string &workspaceLayout() const noexcept;
    [[nodiscard]] int workspaceLayoutVersion() const noexcept;

    // Stores a complete layout snapshot. An empty layout clears both values
    // and returns true. A non-empty layout requires a positive version; an
    // invalid version is rejected without changing the stored state.
    [[nodiscard]] bool setWorkspaceLayout(std::string layout, int version);

    // When false, the application neither restores nor saves the main-window
    // geometry. The stored geometry is kept so re-enabling the preference can
    // restore the last saved layout.
    [[nodiscard]] bool restoreWindowGeometry() const noexcept override;

    // Recent project paths, most recent first. The list is a data facility
    // only: it does not load projects, check that files still exist, or delete
    // anything.
    [[nodiscard]] const std::vector<std::filesystem::path> &
    recentProjects() const noexcept;
    [[nodiscard]] int recentProjectsLimit() const noexcept override;
    [[nodiscard]] std::size_t recentProjectsCount() const noexcept override;

    // Clamps the limit to the supported range. Truncates the list when the new
    // limit is smaller.
    void setRecentProjectsLimit(int limit);

    // Applies a complete user-editable settings snapshot and writes it to disk.
    // Validation or persistence failures leave the service values unchanged, so
    // a failed dialog apply does not leak unsaved state. The recent-projects
    // list is cleared only when the write succeeds.
    [[nodiscard]] core::errors::Result<void>
    applySettings(const ApplicationSettingsValues &values,
                  bool clearRecentProjects) override;

    // Normalizes the path, removes any duplicate entry, and moves the path to
    // the front. Returns true when the stored list changed.
    [[nodiscard]] bool addRecentProject(const std::filesystem::path &path);

    // Removes a matching entry. Never deletes the project file itself.
    [[nodiscard]] bool removeRecentProject(const std::filesystem::path &path);

    // Clears the list. Returns true when it was not already empty.
    [[nodiscard]] bool clearRecentProjects();

private:
    // Private implementation type. It keeps QSettings and all Qt includes out
    // of this public header and out of the gateway interface.
    struct SettingsBackend;

    [[nodiscard]] core::errors::Result<void> migrate(int fromVersion);
    void resetToDefaults();
    void truncateRecentProjects();
    [[nodiscard]] static std::filesystem::path
    normalizePath(const std::filesystem::path &path);

    std::filesystem::path settingsFile_;
    std::unique_ptr<SettingsBackend> backend_;
    int schemaVersion_ = kCurrentSchemaVersion;
    std::string mainWindowGeometry_;
    std::string workspaceLayout_;
    int workspaceLayoutVersion_ = 0;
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
