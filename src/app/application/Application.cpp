#include "application/Application.h"

#include "keymist/core/errors/ErrorHandler.h"
#include "keymist/core/logging/Logger.h"
#include "keymist/ui/MainWindow.h"
#include "logging/QtLogAdapter.h"

#include <QStandardPaths>
#include <QString>
#include <QtGlobal>

#include <exception>
#include <filesystem>

namespace keymist
{

namespace
{

// Never write logs into the installation directory. AppLocalDataLocation is a
// per-user, per-application writable directory on every supported platform.
std::filesystem::path applicationLogDirectory()
{
    const QString base =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);

    if (base.isEmpty())
    {
        return {};
    }

#if defined(_WIN32)
    return std::filesystem::path(base.toStdWString()) / "logs";
#else
    return std::filesystem::path(base.toStdString()) / "logs";
#endif
}

core::logging::LogConfig makeLogConfig()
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
    config.logDirectory = applicationLogDirectory();

    return config;
}

const char *buildConfiguration() noexcept
{
#if defined(KEYMIST_BUILD_TYPE)
    return KEYMIST_BUILD_TYPE;
#elif defined(NDEBUG)
    return "Release";
#else
    return "Debug";
#endif
}

} // namespace

Application::Application(int &argc, char **argv) : QApplication(argc, argv)
{
    configure();
    initializeLogging();
}

Application::~Application()
{
    shutdownLogging();
}

void Application::configure()
{
    setApplicationName(QStringLiteral("Keymist"));
    setApplicationDisplayName(QStringLiteral("Keymist"));
    setApplicationVersion(QStringLiteral(KEYMIST_VERSION));
}

void Application::initializeLogging()
{
    auto &logger = core::logging::Logger::instance();
    const bool fileReady = logger.initialize(makeLogConfig());

    KEYMIST_LOG_INFO("Keymist {} starting", KEYMIST_VERSION);
    KEYMIST_LOG_INFO("Build configuration: {}", buildConfiguration());
    KEYMIST_LOG_INFO("Qt runtime: {}", qVersion());

    if (!fileReady)
    {
        KEYMIST_LOG_WARN(
            "File logging is unavailable; console logging remains active");
    }

    app::logging::installQtMessageHandler();

    KEYMIST_LOG_DEBUG("Log directory: {}", applicationLogDirectory());
}

int Application::run()
{
    KEYMIST_LOG_INFO("Entering the main event loop");

    int exitCode = 0;

    // Scoped ownership keeps destruction order correct: the window is destroyed
    // before logging is shut down, while the QApplication object is still alive.
    {
        ::keymist::ui::MainWindow window;
        window.show();
        exitCode = exec();
    }

    KEYMIST_LOG_INFO("Event loop finished with exit code {}", exitCode);
    shutdownLogging();

    return exitCode;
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
    auto &logger = core::logging::Logger::instance();

    if (!logger.isInitialized())
    {
        return;
    }

    app::logging::uninstallQtMessageHandler();
    KEYMIST_LOG_INFO("Keymist shutting down");
    logger.shutdown();
}

} // namespace keymist
