#include "application/Application.h"

#include "application/ApplicationExitCode.h"
#include "configuration/ConfigurationService.h"
#include "keymist/application/ApplicationServices.h"
#include "keymist/commands/CommandContext.h"
#include "keymist/commands/CommandRegistry.h"
#include "keymist/core/errors/ErrorHandler.h"
#include "keymist/core/logging/Logger.h"
#include "keymist/core/types/Version.h"
#include "keymist/media/probe/FfprobeBackend.h"
#include "keymist/ui/Icons.h"
#include "keymist/ui/Localization.h"
#include "keymist/ui/MainWindow.h"
#include "keymist/ui/MediaImportDialog.h"
#include "keymist/ui/SettingsDialog.h"
#include "keymist/ui/Theme.h"
#include "keymist/ui/WelcomeDialog.h"
#include "keymist/ui/Workspace.h"
#include "logging/QtLogAdapter.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QString>
#include <QtGlobal>

#include <cstddef>
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace keymist
{

namespace
{

core::logging::LogConfig
makeLogConfig(const std::filesystem::path &logDirectory)
{
    core::logging::LogConfig config;

#if defined(NDEBUG)
    config.minimumLevel = core::logging::LogLevel::Info;
#else
    config.minimumLevel = core::logging::LogLevel::Debug;
#endif

    config.consoleEnabled = true;
    config.fileEnabled = true;
    config.colorsEnabled = true;
    config.logDirectory = logDirectory;

    return config;
}

QString toQString(std::string_view text)
{
    if (text.empty())
    {
        return {};
    }

    return QString::fromUtf8(text.data(),
                             static_cast<qsizetype>(text.size()));
}

QString pathToQString(const std::filesystem::path &path)
{
#if defined(_WIN32)
    return QString::fromStdWString(path.wstring());
#else
    return QString::fromStdString(path.string());
#endif
}

// The settings contract stores window geometry as opaque bytes so that the
// application workflow and infrastructure remain Qt-free. Qt's QByteArray
// conversion stays here at the composition/presentation boundary.
QByteArray toQByteArray(std::string_view bytes)
{
    if (bytes.empty())
    {
        return {};
    }

    return QByteArray(bytes.data(), static_cast<qsizetype>(bytes.size()));
}

std::string toStdString(const QByteArray &bytes)
{
    if (bytes.isEmpty())
    {
        return {};
    }

    return std::string(bytes.constData(),
                       static_cast<std::size_t>(bytes.size()));
}

} // namespace

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv), metadata_(applicationMetadata())
{
    setApplicationName(toQString(metadata_.name));
    setApplicationDisplayName(toQString(metadata_.name));
    setApplicationVersion(toQString(metadata_.version));

    if (!metadata_.organization.empty())
    {
        setOrganizationName(toQString(metadata_.organization));
    }
}

Application::~Application()
{
    // Normal shutdown already completed in run(). This covers early returns and
    // construction followed by an exception in main().
    (void)lifecycle_.completeShutdown();
}

int Application::run()
{
    if (lifecycle_.state() != ApplicationState::Uninitialized)
    {
        core::errors::report(
            core::errors::makeError(
                core::errors::ErrorCode::InvalidArgument,
                "Application::run() may only be called once")
                .withModule("application"));

        return static_cast<int>(ApplicationExitCode::StartupFailure);
    }

    if (!startUp())
    {
        KEYMIST_LOG_CRITICAL("Application startup failed; exiting");

        // Cleanup runs in reverse order for the steps that did initialize.
        (void)lifecycle_.completeShutdown();

        return static_cast<int>(ApplicationExitCode::StartupFailure);
    }

    const auto running = lifecycle_.markRunning();

    if (!running)
    {
        reportStartupFailure(running.error());
        (void)lifecycle_.completeShutdown();

        return static_cast<int>(ApplicationExitCode::StartupFailure);
    }

    // When no project is active, show the welcome screen instead of the main
    // window. If the welcome screen is dismissed without creating or opening
    // a project, exit the application.
    if (applicationServices_ &&
        !applicationServices_->projectSession().hasProject())
    {
        const auto welcomeResult = showWelcome();

        // showWelcome() may return an error or result in exit; in either case
        // there is nothing to show, so terminate the event loop.
        if (!welcomeResult ||
            !applicationServices_->projectSession().hasProject())
        {
            return static_cast<int>(ApplicationExitCode::Success);
        }
    }
    else
    {
        mainWindow_->show();
    }

    const int eventLoopExitCode = exec();

    KEYMIST_LOG_INFO("Event loop finished with exit code {}", eventLoopExitCode);

    lifecycle_.requestShutdown();
    const bool cleanupOk = lifecycle_.completeShutdown();

    if (eventLoopExitCode != 0)
    {
        return static_cast<int>(ApplicationExitCode::UnexpectedFailure);
    }

    if (!cleanupOk)
    {
        return static_cast<int>(ApplicationExitCode::ShutdownFailure);
    }

    return static_cast<int>(ApplicationExitCode::Success);
}

bool Application::startUp()
{
    const auto begun = lifecycle_.beginInitialization();

    if (!begun)
    {
        reportStartupFailure(begun.error());
        return false;
    }

    const auto runtime = lifecycle_.initialize(
        "runtime environment", [this]() {
            return initializeRuntimeEnvironment();
        });

    if (!runtime)
    {
        reportStartupFailure(runtime.error());
        return false;
    }

    const auto logging = lifecycle_.initialize(
        "logging", [this]() { return initializeLogging(); },
        [this]() { shutdownLogging(); });

    if (!logging)
    {
        reportStartupFailure(logging.error());
        return false;
    }

    // Logging is now available, so the successful stages can be recorded.
    KEYMIST_LOG_INFO("Initialized: runtime environment");
    KEYMIST_LOG_INFO("Initialized: logging");

    // Error handling needs no separate initialization: it is a value-based
    // system that reports through the logger. Before the logger exists, report()
    // falls back to stderr. This line records that the integration is ready.
    KEYMIST_LOG_INFO("Error handling is ready");

    const auto configuration = lifecycle_.initialize(
        "configuration", [this]() { return initializeConfiguration(); },
        [this]() { shutdownConfiguration(); });

    if (!configuration)
    {
        reportStartupFailure(configuration.error());
        return false;
    }

    KEYMIST_LOG_INFO("Initialized: configuration");

    const auto services = lifecycle_.initialize(
        "application services",
        [this]() { return initializeApplicationServices(); },
        [this]() { shutdownApplicationServices(); });

    if (!services)
    {
        reportStartupFailure(services.error());
        return false;
    }

    KEYMIST_LOG_INFO("Initialized: application services");

    const auto commandStage = lifecycle_.initialize(
        "commands", [this]() { return initializeCommands(); },
        [this]() { shutdownCommands(); });

    if (!commandStage)
    {
        reportStartupFailure(commandStage.error());
        return false;
    }

    KEYMIST_LOG_INFO("Initialized: commands");

    const auto window = lifecycle_.initialize(
        "main window", [this]() { return initializeMainWindow(); },
        [this]() { shutdownMainWindow(); });

    if (!window)
    {
        reportStartupFailure(window.error());
        return false;
    }

    KEYMIST_LOG_INFO("Initialized: main window");

    const auto handlers = lifecycle_.initialize(
        "shutdown handlers", [this]() { return connectShutdownHandlers(); });

    if (!handlers)
    {
        reportStartupFailure(handlers.error());
        return false;
    }

    KEYMIST_LOG_INFO("Initialized: shutdown handlers");

    const auto ready = lifecycle_.markReady();

    if (!ready)
    {
        reportStartupFailure(ready.error());
        return false;
    }

    KEYMIST_LOG_INFO("Startup complete; application is ready");
    return true;
}

core::errors::Result<void> Application::connectShutdownHandlers()
{
    const auto connection =
        connect(this, &QCoreApplication::aboutToQuit, this, [this]() {
            KEYMIST_LOG_INFO("Qt event loop is about to quit");
            lifecycle_.requestShutdown();
        });

    if (!connection)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::InternalFailure,
                   "Cannot connect the Qt shutdown handler")
            .withModule("application");
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::initializeRuntimeEnvironment()
{
    paths_ = resolveApplicationPaths();

    if (paths_.logsDirectory.empty())
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Cannot determine a writable log directory")
            .withModule("application");
    }

    std::error_code ec;
    std::filesystem::create_directories(paths_.logsDirectory, ec);

    if (!ec && !std::filesystem::is_directory(paths_.logsDirectory, ec))
    {
        if (!ec)
        {
            ec = std::make_error_code(std::errc::not_a_directory);
        }
    }

    if (ec)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::FileWriteFailed,
                   "Cannot create the log directory")
            .withModule("application")
            .withDetail(paths_.logsDirectory.string() + ": " + ec.message())
            .withContext("during application startup");
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::initializeLogging()
{
    auto &logger = core::logging::Logger::instance();
    const bool fileReady = logger.initialize(makeLogConfig(paths_.logsDirectory));

    // Console logging is active even when the file could not be opened, so the
    // logger is usable from this point.
    loggingInitialized_ = true;

    app::logging::installQtMessageHandler();

    KEYMIST_LOG_INFO("Keymist {} starting", metadata_.version);
    KEYMIST_LOG_INFO("Build configuration: {}", metadata_.buildType);

    if (!metadata_.commit.empty())
    {
        KEYMIST_LOG_INFO("Build commit: {}", metadata_.commit);
    }

    KEYMIST_LOG_INFO("Qt runtime: {}", qVersion());
    KEYMIST_LOG_INFO("Runtime data directory: {}", paths_.dataDirectory);
    KEYMIST_LOG_INFO("Runtime config directory: {}", paths_.configDirectory);
    KEYMIST_LOG_INFO("Runtime cache directory: {}", paths_.cacheDirectory);
    KEYMIST_LOG_INFO("Log directory: {}", paths_.logsDirectory);

    if (!fileReady)
    {
        KEYMIST_LOG_WARN(
            "File logging is unavailable; console logging remains active");
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::initializeConfiguration()
{
    if (paths_.configDirectory.empty())
    {
        // Settings are optional. The application can run with defaults when the
        // platform cannot provide a configuration directory.
        core::errors::report(
            core::errors::makeError(
                core::errors::ErrorCode::ResourceUnavailable,
                "Cannot determine a configuration directory")
                .withModule("application"),
            "application settings will not be persisted");

        return core::errors::Result<void>::success();
    }

    configuration_ = std::make_unique<configuration::ConfigurationService>(
        configuration::configurationFilePath(paths_));

    const auto loaded = configuration_->load();

    if (!loaded)
    {
        // A damaged or unreadable settings file must not prevent startup. The
        // service is read-only in this case, so the file is not overwritten.
        core::errors::report(loaded.error(),
                             "application settings were not loaded; using "
                             "defaults");
    }

    KEYMIST_LOG_INFO("Configuration file: {}", configuration_->settingsFile());
    KEYMIST_LOG_INFO("Configuration schema version: {}",
                     configuration_->schemaVersion());

    if (loaded && configuration_->isReadOnly())
    {
        KEYMIST_LOG_WARN(
            "Application settings are read-only; changes will not be saved");
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::initializeApplicationServices()
{
    const auto version = core::types::Version::parse(metadata_.version);

    if (!version)
    {
        return core::errors::Result<void>::failure(
            version.error().withContext(
                "during application services initialization"));
    }

    application::ApplicationServices::Dependencies dependencies;
    dependencies.applicationVersion = version.value();
    dependencies.probeBackend =
        std::make_unique<media::probe::FfprobeBackend>();

    // The services are owned for the rest of the application lifetime. The
    // project session, probe workers, media import, and timeline services are
    // destroyed in reverse construction order during shutdown.
    applicationServices_ = std::make_unique<application::ApplicationServices>(
        std::move(dependencies));

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::initializeCommands()
{
    commandRegistry_ = std::make_unique<commands::CommandRegistry>();

    const auto registered = app::commands::registerApplicationCommands(
        *commandRegistry_, *this);

    if (!registered)
    {
        return registered;
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::initializeMainWindow()
{
    if (!commandRegistry_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::InternalFailure,
                   "Cannot create the main window without a command registry")
            .withModule("application")
            .withContext("during main window initialization");
    }

    // Presentation-wide setup happens before any widget is constructed so the
    // window, dialogs, and future panels share one palette and stylesheet.
    ui::applyDarkTheme(*this);
    localization_ = std::make_unique<ui::Localization>(*this);
    setWindowIcon(ui::icon(ui::IconName::Application));

    // make_unique may throw std::bad_alloc; the lifecycle converts exceptions
    // from startup actions into a structured error.
    mainWindow_ = std::make_unique<ui::MainWindow>(
        *commandRegistry_, commands::CommandContext::application());

    using ui::MainMenu;
    namespace appCommands = app::commands;

    // File menu.
    mainWindow_->addMenuCommand(MainMenu::File, appCommands::newProjectCommandId());
    mainWindow_->addMenuCommand(MainMenu::File, appCommands::openProjectCommandId());
    mainWindow_->addMenuCommand(MainMenu::File, appCommands::importMediaCommandId());
    (void)mainWindow_->openRecentMenu();
    mainWindow_->addMenuCommand(MainMenu::File, appCommands::saveProjectCommandId());
    mainWindow_->addMenuCommand(MainMenu::File, appCommands::saveProjectAsCommandId());
    mainWindow_->addMenuSeparator(MainMenu::File);
    mainWindow_->addMenuCommand(MainMenu::File, appCommands::projectSettingsCommandId());
    mainWindow_->addMenuCommand(MainMenu::File, appCommands::closeProjectCommandId());
    mainWindow_->addMenuSeparator(MainMenu::File);
    mainWindow_->addMenuCommand(MainMenu::File, appCommands::exitCommandId());

    // Edit menu.
    mainWindow_->addMenuCommand(MainMenu::Edit, appCommands::undoCommandId());
    mainWindow_->addMenuCommand(MainMenu::Edit, appCommands::redoCommandId());
    mainWindow_->addMenuSeparator(MainMenu::Edit);
    mainWindow_->addMenuCommand(MainMenu::Edit, appCommands::cutCommandId());
    mainWindow_->addMenuCommand(MainMenu::Edit, appCommands::copyCommandId());
    mainWindow_->addMenuCommand(MainMenu::Edit, appCommands::pasteCommandId());
    mainWindow_->addMenuCommand(MainMenu::Edit, appCommands::duplicateCommandId());
    mainWindow_->addMenuCommand(MainMenu::Edit, appCommands::deleteCommandId());
    mainWindow_->addMenuSeparator(MainMenu::Edit);
    mainWindow_->addMenuCommand(MainMenu::Edit, appCommands::openSettingsCommandId());

    // View menu.
    if (QMenu *workspaces = mainWindow_->workspacesMenu())
    {
        mainWindow_->addMenuSubmenuCommand(workspaces,
                                           appCommands::defaultWorkspaceCommandId());
    }
    mainWindow_->addMenuCommand(MainMenu::View, appCommands::resetWorkspaceCommandId());
    if (QMenu *panels = mainWindow_->panelsMenu())
    {
        mainWindow_->addMenuSubmenuCommand(panels, appCommands::mediaLibraryPanelCommandId());
        mainWindow_->addMenuSubmenuCommand(panels, appCommands::propertiesPanelCommandId());
        mainWindow_->addMenuSubmenuCommand(panels, appCommands::timelinePanelCommandId());
    }
    if (QMenu *zoom = mainWindow_->zoomMenu())
    {
        mainWindow_->addMenuSubmenuCommand(zoom, appCommands::zoomInCommandId());
        mainWindow_->addMenuSubmenuCommand(zoom, appCommands::zoomOutCommandId());
        mainWindow_->addMenuSubmenuCommand(zoom, appCommands::resetZoomCommandId());
    }

    // Playback menu.
    mainWindow_->addMenuCommand(MainMenu::Playback, appCommands::playPauseCommandId());
    mainWindow_->addMenuCommand(MainMenu::Playback, appCommands::stopPlaybackCommandId());
    mainWindow_->addMenuSeparator(MainMenu::Playback);
    mainWindow_->addMenuCommand(MainMenu::Playback, appCommands::previousFrameCommandId());
    mainWindow_->addMenuCommand(MainMenu::Playback, appCommands::nextFrameCommandId());

    // Tools menu.
    mainWindow_->addMenuCommand(MainMenu::Tools, appCommands::selectionToolCommandId());
    mainWindow_->addMenuCommand(MainMenu::Tools, appCommands::moveToolCommandId());
    mainWindow_->addMenuCommand(MainMenu::Tools, appCommands::trimToolCommandId());
    mainWindow_->addMenuCommand(MainMenu::Tools, appCommands::splitToolCommandId());

    // Help menu.
    mainWindow_->addMenuCommand(MainMenu::Help, appCommands::documentationCommandId());
    mainWindow_->addMenuCommand(MainMenu::Help, appCommands::keyboardShortcutsCommandId());
    mainWindow_->addMenuCommand(MainMenu::Help, appCommands::reportIssueCommandId());
    mainWindow_->addMenuSeparator(MainMenu::Help);
    mainWindow_->addMenuCommand(MainMenu::Help, appCommands::aboutCommandId());

    // Main toolbar: project actions, edit history, and editing tools.
    mainWindow_->addToolBarCommand(appCommands::newProjectCommandId());
    mainWindow_->addToolBarCommand(appCommands::openProjectCommandId());
    mainWindow_->addToolBarCommand(appCommands::saveProjectCommandId());
    mainWindow_->addToolBarSeparator();
    mainWindow_->addToolBarCommand(appCommands::undoCommandId());
    mainWindow_->addToolBarCommand(appCommands::redoCommandId());
    mainWindow_->addToolBarSeparator();
    mainWindow_->addToolBarCommand(appCommands::selectionToolCommandId());
    mainWindow_->addToolBarCommand(appCommands::moveToolCommandId());
    mainWindow_->addToolBarCommand(appCommands::splitToolCommandId());

    // A dock closed through its own title-bar button must keep the matching
    // View > Show/Hide Panels check state in sync.
    connect(&mainWindow_->workspace(), &ui::Workspace::panelVisibilityChanged,
            this, [this](const QString &panelId, bool) {
                if (!mainWindow_)
                {
                    return;
                }

                const std::string id = panelId.toStdString();

                if (id == "media_library")
                {
                    mainWindow_->refreshCommand(
                        app::commands::mediaLibraryPanelCommandId());
                }
                else if (id == "properties")
                {
                    mainWindow_->refreshCommand(
                        app::commands::propertiesPanelCommandId());
                }
                else if (id == "timeline")
                {
                    mainWindow_->refreshCommand(
                        app::commands::timelinePanelCommandId());
                }
            });

    if (applicationServices_ != nullptr)
    {
        const auto &session = applicationServices_->projectSession();

        if (session.hasProject() && session.project() != nullptr)
        {
            mainWindow_->setProjectDisplay(
                QString::fromStdString(session.project()->metadata().name()),
                session.isModified());
        }
        else
        {
            mainWindow_->setProjectDisplay({}, false);
        }
    }

    restoreMainWindowGeometry();
    restoreMainWindowWorkspace();
    return core::errors::Result<void>::success();
}

void Application::restoreMainWindowWorkspace()
{
    preserveStoredWorkspaceLayout_ = false;

    if (!configuration_ || !mainWindow_ || !configuration_->isLoaded() ||
        !configuration_->hasWorkspaceLayout())
    {
        return;
    }

    const int storedVersion = configuration_->workspaceLayoutVersion();

    if (storedVersion > ui::Workspace::kLayoutVersion)
    {
        // Do not overwrite a layout written by a newer Keymist version.
        preserveStoredWorkspaceLayout_ = true;
        KEYMIST_LOG_WARN(
            "Saved workspace layout version {} is newer than supported "
            "version {}; using the default layout and preserving the stored "
            "layout",
            storedVersion, ui::Workspace::kLayoutVersion);
        mainWindow_->resetWorkspace();
        return;
    }

    if (storedVersion != ui::Workspace::kLayoutVersion)
    {
        KEYMIST_LOG_INFO(
            "Saved workspace layout version {} is outdated; using the default "
            "layout",
            storedVersion);
        mainWindow_->resetWorkspace();
        return;
    }

    const QByteArray layout =
        toQByteArray(configuration_->workspaceLayout());

    if (layout.isEmpty() || !mainWindow_->restoreWorkspaceLayout(layout))
    {
        KEYMIST_LOG_WARN(
            "Saved workspace layout is invalid; using the default layout");
    }
}

void Application::restoreMainWindowGeometry()
{
    if (!configuration_ || !mainWindow_)
    {
        return;
    }

    if (!configuration_->restoreWindowGeometry())
    {
        KEYMIST_LOG_INFO(
            "Main window geometry restoration is disabled in settings");
        return;
    }

    const QByteArray geometry =
        toQByteArray(configuration_->mainWindowGeometry());

    if (geometry.isEmpty())
    {
        return;
    }

    if (!mainWindow_->restoreGeometry(geometry))
    {
        KEYMIST_LOG_WARN(
            "Saved main window geometry is invalid; using the default size");
        return;
    }

    // QWidget::restoreGeometry() also moves a window that would otherwise be
    // restored entirely outside the available screens, so no additional
    // screen geometry check is required here.
}

bool Application::isWorkspaceAvailable() const noexcept
{
    return mainWindow_ != nullptr;
}

bool Application::isWorkspacePanelVisible(
    std::string_view panelId) const noexcept
{
    if (!mainWindow_)
    {
        return false;
    }

    const std::string id(panelId);
    const auto &workspace = mainWindow_->workspace();
    return workspace.containsPanel(id) && workspace.isPanelVisible(id);
}

core::errors::Result<void>
Application::toggleWorkspacePanel(std::string_view panelId)
{
    if (!mainWindow_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "The workspace is not available yet.")
            .withModule("application")
            .withContext("while toggling a workspace panel");
    }

    auto &workspace = mainWindow_->workspace();
    const std::string id(panelId);

    if (!workspace.containsPanel(id))
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::InvalidArgument,
                   "Unknown workspace panel identifier")
            .withModule("application")
            .withDetail(id);
    }

    if (workspace.isCentralPanel(id))
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::InvalidArgument,
                   "The central workspace panel cannot be hidden")
            .withModule("application")
            .withDetail(id);
    }

    const bool visible = !workspace.isPanelVisible(id);
    workspace.setPanelVisible(id, visible);
    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::resetWorkspace()
{
    if (!mainWindow_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "The workspace is not available yet.")
            .withModule("application")
            .withContext("while resetting the workspace");
    }

    preserveStoredWorkspaceLayout_ = false;
    mainWindow_->resetWorkspace();
    mainWindow_->refreshAllCommands();
    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::showAbout()
{
    return showAboutDialog();
}

core::errors::Result<void> Application::showAboutDialog()
{
    if (!mainWindow_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Cannot show application information without an active "
                   "main window")
            .withModule("application")
            .withContext("while showing application information");
    }

    QString details = QCoreApplication::translate(
                          "Commands", "Keymist version: %1")
                          .arg(toQString(metadata_.version));
    details += QLatin1Char('\n') +
               QCoreApplication::translate("Commands", "Qt version: %1")
                   .arg(QString::fromLatin1(qVersion()));

    if (!metadata_.buildType.empty())
    {
        details += QLatin1Char('\n') +
                   QCoreApplication::translate("Commands", "Build type: %1")
                       .arg(toQString(metadata_.buildType));
    }

    if (!metadata_.commit.empty())
    {
        details += QLatin1Char('\n') +
                   QCoreApplication::translate("Commands", "Commit: %1")
                       .arg(toQString(metadata_.commit));
    }

    QMessageBox::about(mainWindow_.get(),
                       QCoreApplication::translate("Commands",
                                                   "About Keymist"),
                       details);
    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::importMedia()
{
    if (!mainWindow_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Cannot import media without an active main window")
            .withModule("application")
            .withContext("while importing media");
    }

    if (!applicationServices_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Application services are not available")
            .withModule("application")
            .withContext("while importing media");
    }

    if (!applicationServices_->projectSession().hasProject())
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Cannot import media without an active project")
            .withModule("application")
            .withContext("while importing media");
    }

    ui::MediaImportDialog dialog(
        applicationServices_->projectSession(),
        applicationServices_->mediaImport(),
        mainWindow_.get());

    dialog.exec();

    // Refresh the UI to reflect any newly imported media.
    mainWindow_->refreshAllCommands();

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::newProject()
{
    if (!applicationServices_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Application services are not available")
            .withModule("application")
            .withContext("while creating a new project");
    }

    auto &session = applicationServices_->projectSession();

    // When a project is already open, prompt to save/discard/cancel through
    // the existing session workflow. createNew() already protects against
    // discarding unsaved changes unless explicitly requested.
    if (session.hasProject() && session.isModified())
    {
        const auto button = QMessageBox::question(
            mainWindow_.get(), QObject::tr("Unsaved Changes"),
            QObject::tr("The current project has unsaved changes. Create a "
                        "new project and discard unsaved changes?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

        if (button == QMessageBox::Cancel)
        {
            return core::errors::Result<void>::failure(
                core::errors::makeError(
                    core::errors::ErrorCode::OperationCancelled,
                    "New project cancelled by user")
                    .withModule("application")
                    .withContext("while creating a new project"));
        }

        if (button == QMessageBox::Save)
        {
            const auto saved = session.save();
            if (!saved)
            {
                return saved;
            }
        }
    }

    // Prompt for a project name using a simple dialog.
    bool ok = false;
    const QString name = QInputDialog::getText(
        mainWindow_.get(), QObject::tr("New Project"),
        QObject::tr("Project name:"), QLineEdit::Normal,
        QObject::tr("Untitled Project"), &ok);

    if (!ok || name.isEmpty())
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::OperationCancelled,
                "New project cancelled by user")
                .withModule("application")
                .withContext("while creating a new project"));
    }

    const auto created =
        session.createNew(toStdString(name), false, "Media");

    if (!created)
    {
        return created;
    }

    // Show the main window now that a project is active.
    if (mainWindow_)
    {
        mainWindow_->setProjectDisplay(
            QString::fromStdString(session.project()->metadata().name()),
            session.isModified());
        mainWindow_->show();
    }

    // Register the new project as recent once it has a file path (after save).
    // For now, the unsaved project is active and will be registered on save.

    return core::errors::Result<void>::success();
}

core::errors::Result<void>
Application::openProject(const std::filesystem::path &path)
{
    if (!applicationServices_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Application services are not available")
            .withModule("application")
            .withContext("while opening a project");
    }

    auto &session = applicationServices_->projectSession();

    // When no path is supplied (menu invocation), show a file picker.
    std::filesystem::path projectPath = path;
    if (projectPath.empty())
    {
        const QString file = QFileDialog::getOpenFileName(
            mainWindow_.get(), QObject::tr("Open Keymist Project"), {},
            QObject::tr("Keymist Projects (*.keymist);;All Files (*)"));

        if (file.isEmpty())
        {
            return core::errors::Result<void>::failure(
                core::errors::makeError(
                    core::errors::ErrorCode::OperationCancelled,
                    "Open project cancelled by user")
                    .withModule("application")
                    .withContext("while opening a project"));
        }

        projectPath = std::filesystem::path(toStdString(file));
    }

    // Protect against discarding unsaved changes.
    if (session.hasProject() && session.isModified())
    {
        const auto button = QMessageBox::question(
            mainWindow_.get(), QObject::tr("Unsaved Changes"),
            QObject::tr("The current project has unsaved changes. Open "
                        "another project and discard unsaved changes?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

        if (button == QMessageBox::Cancel)
        {
            return core::errors::Result<void>::failure(
                core::errors::makeError(
                    core::errors::ErrorCode::OperationCancelled,
                    "Open project cancelled by user")
                    .withModule("application")
                    .withContext("while opening a project"));
        }

        if (button == QMessageBox::Save)
        {
            const auto saved = session.save();
            if (!saved)
            {
                return saved;
            }
        }
    }

    const auto opened = session.open(projectPath);

    if (!opened)
    {
        QMessageBox::warning(
            mainWindow_.get(), QObject::tr("Open Project"),
            QObject::tr("Could not open the project: %1")
                .arg(toQString(opened.error().format())));
        return opened;
    }

    // Register as recent.
    if (applicationServices_ && configuration_)
    {
        configuration_->addRecentProject(projectPath);
    }

    // Show the main window with the project loaded.
    if (mainWindow_)
    {
        mainWindow_->setProjectDisplay(
            QString::fromStdString(session.project()->metadata().name()),
            session.isModified());
        mainWindow_->show();
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::showWelcome()
{
    if (applicationServices_ && applicationServices_->projectSession().
        hasProject())
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::ResourceUnavailable,
                "Cannot show welcome screen with an active project")
                .withModule("application")
                .withContext("while showing welcome screen"));
    }

    if (!mainWindow_)
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::ResourceUnavailable,
                "Main window is not available")
                .withModule("application")
                .withContext("while showing welcome screen"));
    }

    welcomeDialog_ = std::make_unique<ui::WelcomeDialog>(
        applicationServices_->projectSession(), *this,
        *configuration_, mainWindow_.get());

    const auto resultCode = welcomeDialog_->exec();

    const auto result = welcomeDialog_->result();
    welcomeDialog_.reset();

    if (resultCode == QDialog::Rejected &&
        result.action == WelcomeDialogResult::Action::Exit)
    {
        return exitApplication();
    }

    // When a project was created or opened, the session now has a project and
    // the main window has been shown by the create/open handlers. The welcome
    // dialog has already been dismissed.
    return core::errors::Result<void>::success();
}

bool Application::isSettingsAvailable() const noexcept
{
    return configuration_ != nullptr;
}

core::errors::Result<void> Application::openSettingsDialog()
{
    if (!mainWindow_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Cannot open settings without an active main window")
            .withModule("application")
            .withContext("while opening application settings");
    }

    if (!configuration_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Application settings are unavailable because no "
                   "configuration directory could be resolved")
            .withModule("application")
            .withContext("while opening application settings");
    }

    ui::SettingsDialogInfo info;
    info.applicationName = toQString(metadata_.name);
    info.version = toQString(metadata_.version);
    info.buildType = toQString(metadata_.buildType);
    info.commit = toQString(metadata_.commit);
    info.qtVersion = QString::fromLatin1(qVersion());
    info.settingsFile = pathToQString(configuration_->settingsFile());

    // ConfigurationService implements the Qt-free ApplicationSettingsGateway
    // contract. The dialog receives only the contract reference and never the
    // QSettings-backed storage type.
    ui::SettingsDialog dialog(*configuration_, std::move(info),
                              mainWindow_.get());
    dialog.exec();

    return core::errors::Result<void>::success();
}

core::errors::Result<void> Application::openSettings()
{
    return openSettingsDialog();
}

core::errors::Result<void> Application::exitApplication()
{
    if (!mainWindow_)
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::ResourceUnavailable,
                   "Cannot exit without an active main window")
            .withModule("application")
            .withContext("while closing the application");
    }

    if (!mainWindow_->close())
    {
        return core::errors::makeError(
                   core::errors::ErrorCode::OperationCancelled,
                   "The main window did not accept the close request")
            .withModule("application")
            .withContext("while closing the application");
    }

    return core::errors::Result<void>::success();
}

void Application::shutdownMainWindow()
{
    if (!mainWindow_)
    {
        return;
    }

    if (!configuration_ || !configuration_->isLoaded() ||
        configuration_->isReadOnly())
    {
        mainWindow_.reset();
        return;
    }

    if (configuration_->restoreWindowGeometry())
    {
        configuration_->setMainWindowGeometry(
            toStdString(mainWindow_->saveGeometry()));
    }

    // A layout written by a newer Keymist version was preserved during
    // startup; never overwrite it with a layout this version cannot represent.
    if (!preserveStoredWorkspaceLayout_)
    {
        const QByteArray layout = mainWindow_->saveWorkspaceLayout();

        if (!layout.isEmpty())
        {
            (void)configuration_->setWorkspaceLayout(
                toStdString(layout), ui::Workspace::kLayoutVersion);
        }
    }

    mainWindow_.reset();
}

void Application::shutdownCommands() noexcept
{
    if (!commandRegistry_)
    {
        return;
    }

    commandRegistry_->shutdown();
    commandRegistry_.reset();
}

void Application::shutdownApplicationServices() noexcept
{
    // Destroying the aggregate stops the probe workers and then releases the
    // session; no service outlives its dependencies.
    applicationServices_.reset();
}

void Application::shutdownConfiguration()
{
    if (!configuration_)
    {
        return;
    }

    // A service that failed to load has already reported the read failure and
    // must not report a second, misleading write failure during shutdown.
    if (configuration_->isLoaded())
    {
        // This cleanup runs after the main window cleanup, so the geometry
        // saved by shutdownMainWindow() is included in the same write.
        const auto saved = configuration_->save();

        if (!saved)
        {
            core::errors::report(saved.error(),
                                 "while saving application settings");
        }
    }

    configuration_.reset();
}

bool Application::notify(QObject *receiver, QEvent *event)
{
    try
    {
        return QApplication::notify(receiver, event);
    }
    catch (const std::exception &exception)
    {
        core::errors::report(core::errors::fromException(exception));
        return false;
    }
    catch (...)
    {
        core::errors::report(
            core::errors::fromException(std::current_exception()));
        return false;
    }
}

void Application::shutdownLogging() noexcept
{
    if (!loggingInitialized_)
    {
        return;
    }

    loggingInitialized_ = false;

    auto &logger = core::logging::Logger::instance();

    if (!logger.isInitialized())
    {
        return;
    }

    app::logging::uninstallQtMessageHandler();
    KEYMIST_LOG_INFO("Keymist shutting down");
    logger.shutdown();
}

void Application::reportStartupFailure(
    const core::errors::Error &error) noexcept
{
    // The lifecycle already added the failing step as context. Report once, at
    // the layer that decides startup cannot continue.
    core::errors::report(error, "application startup failed");
}

} // namespace keymist
