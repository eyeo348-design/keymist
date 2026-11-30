#include "application/Application.h"

#include "keymist/ui/MainWindow.h"

#include <QString>

namespace keymist
{

Application::Application(int &argc, char **argv) : QApplication(argc, argv)
{
    configure();
}

void Application::configure()
{
    setApplicationName(QStringLiteral("Keymist"));
    setApplicationDisplayName(QStringLiteral("Keymist"));
    setApplicationVersion(QStringLiteral(KEYMIST_VERSION));
}

int Application::run()
{
    // Stack ownership keeps destruction order correct: the window is destroyed
    // when run() returns, while the QApplication object is still alive.
    ::keymist::ui::MainWindow window;
    window.show();

    return exec();
}

} // namespace keymist
