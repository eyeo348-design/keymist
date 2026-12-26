#pragma once

// Welcome screen shown when Keymist launches without an active project.
//
// The dialog provides entry points for creating a new project, opening an
// existing project, and reopening recent projects. It is presentation-only:
// all project creation and opening logic delegates to ProjectSession through
// the ApplicationCommandHost, and recent-project storage delegates to the
// existing ConfigurationService.
//
// The caller must ensure session, command host, and settings outlive the
// dialog.

#include <QDialog>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class QLabel;
class QListWidget;
class QPushButton;
class QVBoxLayout;

namespace keymist::application
{
class ApplicationCommandHost;
class ProjectSession;
} // namespace keymist::application

namespace keymist::configuration
{
class ApplicationSettingsGateway;
} // namespace keymist::configuration

namespace keymist::ui
{

// One recent-project entry displayed in the welcome screen.
struct RecentProjectEntry
{
    std::filesystem::path path;
    std::string displayName;
};

// Result of the welcome dialog: which action the user chose and any project
// path involved.
struct WelcomeDialogResult
{
    enum class Action : int
    {
        None = 0,
        NewProject,
        OpenProject,
        OpenRecentProject,
        Exit,
    };

    Action action = Action::None;
    std::filesystem::path projectPath;
};

// Modal welcome dialog. The caller must ensure all borrowed services outlive
// the dialog.
class WelcomeDialog final : public QDialog
{
    Q_OBJECT

public:
    WelcomeDialog(
        application::ProjectSession &session,
        application::ApplicationCommandHost &commandHost,
        configuration::ApplicationSettingsGateway &settings,
        QWidget *parent = nullptr);
    ~WelcomeDialog() override;

    WelcomeDialog(const WelcomeDialog &) = delete;
    WelcomeDialog &operator=(const WelcomeDialog &) = delete;
    WelcomeDialog(WelcomeDialog &&) = delete;
    WelcomeDialog &operator=(WelcomeDialog &&) = delete;

    // Returns the aggregated result of the last exec() call.
    [[nodiscard]] WelcomeDialogResult result() const noexcept;

public slots:
    // Opens a native file dialog to select a project file to open.
    void openProjectFile();

    // Removes the selected recent project from the list (does not delete the
    // project file).
    void removeRecentProject();

    // Shows the selected recent project's folder in the system file manager,
    // when supported by the platform.
    void showRecentProjectInFileManager();

private:
    void buildUi();
    void refreshRecentProjects();
    void updateActionState();
    void showWelcomeResult(const WelcomeDialogResult &result);

    // Creates a new project through the command host and returns the project
    // path (empty when the project is unsaved).
    [[nodiscard]] std::filesystem::path createNewProject();

    // Opens the project at path through the command host. Returns true when
    // the project opened successfully.
    [[nodiscard]] bool openExistingProject(const std::filesystem::path &path);

    application::ProjectSession &session_;
    application::ApplicationCommandHost &commandHost_;
    configuration::ApplicationSettingsGateway &settings_;

    QVBoxLayout *mainLayout_ = nullptr;
    QLabel *headerLabel_ = nullptr;
    QLabel *versionLabel_ = nullptr;
    QListWidget *recentList_ = nullptr;
    QPushButton *newProjectButton_ = nullptr;
    QPushButton *openProjectButton_ = nullptr;
    QPushButton *settingsButton_ = nullptr;
    QPushButton *exitButton_ = nullptr;

    WelcomeDialogResult dialogResult_;
};

} // namespace keymist::ui
