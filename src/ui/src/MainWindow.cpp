#include "keymist/ui/MainWindow.h"

#include "keymist/ui/CommandAction.h"

#include <QCoreApplication>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

namespace
{

// Loads the short startup message from the Qt resource system. The fallback
// keeps the window usable if the resource is ever removed.
QString aboutText()
{
    QFile file(QStringLiteral(":/app/about.txt"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return QStringLiteral("Qt 6 Widgets integration is ready.");
    }

    return QString::fromUtf8(file.readAll()).trimmed();
}

} // namespace

namespace keymist::ui
{

MainWindow::MainWindow(commands::CommandRegistry &registry,
                       commands::CommandContext context, QWidget *parent)
    : QMainWindow(parent), registry_(&registry), context_(context)
{
    setWindowTitle(QCoreApplication::applicationName());

    fileMenu_ = menuBar()->addMenu(tr("&File"));

    // Ownership follows Qt conventions: the central widget is parented to the
    // window, and the layout and label are parented to the central widget.
    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);

    auto *message = new QLabel(
        QStringLiteral("Keymist %1\n\n%2").arg(QCoreApplication::applicationVersion(), aboutText()),
        central);
    message->setAlignment(Qt::AlignCenter);
    message->setWordWrap(true);

    layout->addWidget(message);
    setCentralWidget(central);

    // An initial size in device-independent pixels. Qt 6 applies the platform
    // scale factor automatically; no fixed size is enforced.
    resize(1280, 800);
}

CommandAction *MainWindow::addFileCommand(const commands::CommandId &commandId)
{
    auto *action =
        new CommandAction(*registry_, commandId, context_, this);
    commandActions_.push_back(action);

    if (fileMenu_ != nullptr)
    {
        fileMenu_->addAction(action);
    }

    return action;
}

void MainWindow::addFileSeparator()
{
    if (fileMenu_ != nullptr)
    {
        fileMenu_->addSeparator();
    }
}

void MainWindow::refreshCommand(const commands::CommandId &commandId)
{
    for (CommandAction *action : commandActions_)
    {
        if (action != nullptr && action->commandId() == commandId)
        {
            action->refresh();
        }
    }
}

} // namespace keymist::ui
