#include "logging/QtLogAdapter.h"

#include "keymist/core/logging/Logger.h"

#include <QByteArray>
#include <QString>
#include <QtGlobal>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace keymist::app::logging
{

namespace
{

std::atomic<bool> g_installed{false};
std::atomic<QtMessageHandler> g_previousHandler{nullptr};
thread_local bool g_inHandler = false;

core::logging::LogLevel toLogLevel(QtMsgType type) noexcept
{
    switch (type)
    {
    case QtDebugMsg:
        return core::logging::LogLevel::Debug;
    case QtInfoMsg:
        return core::logging::LogLevel::Info;
    case QtWarningMsg:
        return core::logging::LogLevel::Warn;
    case QtCriticalMsg:
        return core::logging::LogLevel::Error;
    case QtFatalMsg:
        return core::logging::LogLevel::Critical;
    }

    return core::logging::LogLevel::Info;
}

void messageHandler(QtMsgType type, const QMessageLogContext &context,
                    const QString &message)
{
    // A message emitted while this handler is already running would recurse.
    // Dropping it is safer than looping or invoking the previous handler.
    if (g_inHandler)
    {
        return;
    }

    g_inHandler = true;

    struct Reset
    {
        ~Reset()
        {
            g_inHandler = false;
        }
    };

    [[maybe_unused]] Reset reset;

    try
    {
        const QByteArray utf8 = message.toUtf8();
        const std::string_view text(utf8.constData(),
                                    static_cast<std::size_t>(utf8.size()));

        const char *file = context.file != nullptr ? context.file : "";
        const char *function =
            context.function != nullptr ? context.function : "";
        const auto line = context.line > 0
                              ? static_cast<std::uint_least32_t>(context.line)
                              : std::uint_least32_t{0};

        core::logging::Logger::instance().log(toLogLevel(type), "qt", text,
                                               file, function, line);
    }
    catch (...)
    {
        // Qt message handling must never throw into the Qt event loop.
    }
}

} // namespace

void installQtMessageHandler() noexcept
{
    bool expected = false;

    if (!g_installed.compare_exchange_strong(expected, true))
    {
        return;
    }

    g_previousHandler.store(qInstallMessageHandler(messageHandler),
                           std::memory_order_release);
}

void uninstallQtMessageHandler() noexcept
{
    bool expected = true;

    if (!g_installed.compare_exchange_strong(expected, false))
    {
        return;
    }

    qInstallMessageHandler(
        g_previousHandler.exchange(nullptr, std::memory_order_acq_rel));
}

} // namespace keymist::app::logging
