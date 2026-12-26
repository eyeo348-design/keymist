#pragma once

#include "application/ApplicationCommands.h"
#include "application/ApplicationLifecycle.h"
#include "application/ApplicationMetadata.h"
#include "application/ApplicationPaths.h"

#include <QApplication>

#include <filesystem>
#include <memory>
#include <string_view>

class QEvent;

namespace keymist::commands
{
class CommandRegistry;
}

namespace keymist::ui
{
class Localization;
class MainWindow;
class WelcomeDialog;
}

namespace keymist::application
{
class ApplicationServices;
}

namespace keymist::configuration
{
class ConfigurationService;
}

namespace keymist
{

// Owns the Qt application object and coordinates startup and shutdown through
// ApplicationLifecycle.
//
// Construction is deliberately small: it creates the QApplication and applies
// application metadata. Everything that can fail runs in run(), where a
// structured error and a nonzero exit code can be produced. The main window is
// created during startup but shown only after every required step succeeded.
class Application final : public QApplication,
                          private app::commands::ApplicationCommandHost
{
public:
    Application(int &argc, char **argv);
    ~Application() override;

    // Runs the startup sequence, the Qt event loop, and shutdown. May be called
    // once; the return value is the process exit code.
    int run();

    // Last-resort boundary for exceptions thrown by event handlers. Qt does not
    // support exceptions crossing its event loop, so they are converted into an
    // Error, reported, and contained here. This is not an attempt to recover
    // from corrupted state.
    bool notify(QObject *receiver, QEvent *event) override;

private:
    // ApplicationCommandHost operations invoked by the registered commands.
    [[nodiscard]] bool isSettingsAvailable() const noexcept override;
    [[nodiscard]] core::errors::Result<void> openSettings() override;
    [[nodiscard]] core::errors::Result<void> exitApplication() override;
    [[nodiscard]] bool isWorkspaceAvailable() const noexcept override;
    [[nodiscard]] bool
    isWorkspacePanelVisible(std::string_view panelId) const noexcept override;
    [[nodiscard]] core::errors::Result<void>
    toggleWorkspacePanel(std::string_view panelId) override;
    [[nodiscard]] core::errors::Result<void> resetWorkspace() override;
    [[nodiscard]] core::errors::Result<void> showAbout() override;
    [[nodiscard]] core::errors::Result<void> importMedia() override;
    [[nodiscard]] core::errors::Result<void> newProject() override;
    [[nodiscard]] core::errors::Result<void>
    openProject(const std::filesystem::path &path) override;
    [[nodiscard]] core::errors::Result<void> showWelcome() override;

    bool startUp();

    core::errors::Result<void> connectShutdownHandlers();

    core::errors::Result<void> initializeRuntimeEnvironment();
    core::errors::Result<void> initializeLogging();
    core::errors::Result<void> initializeConfiguration();
    core::errors::Result<void> initializeApplicationServices();
    core::errors::Result<void> initializeCommands();
    core::errors::Result<void> initializeMainWindow();
    void shutdownMainWindow();
    void shutdownCommands() noexcept;
    void shutdownApplicationServices() noexcept;
    void shutdownConfiguration();
    void restoreMainWindowGeometry();
    void restoreMainWindowWorkspace();
    [[nodiscard]] core::errors::Result<void> openSettingsDialog();
    [[nodiscard]] core::errors::Result<void> showAboutDialog();
    void shutdownLogging() noexcept;

    void reportStartupFailure(const core::errors::Error &error) noexcept;

    ApplicationMetadata metadata_;
    ApplicationPaths paths_;
    ApplicationLifecycle lifecycle_;
    std::unique_ptr<configuration::ConfigurationService> configuration_;
    std::unique_ptr<application::ApplicationServices> applicationServices_;
    std::unique_ptr<commands::CommandRegistry> commandRegistry_;
    std::unique_ptr<ui::MainWindow> mainWindow_;
    std::unique_ptr<ui::WelcomeDialog> welcomeDialog_;
    std::unique_ptr<ui::Localization> localization_;
    bool loggingInitialized_ = false;
    bool preserveStoredWorkspaceLayout_ = false;
};

} // namespace keymist
