#include "keymist/ui/MainWindow.h"

#include <QAction>
#include <QCoreApplication>
#include <QFile>
#include <QKeySequence>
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

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(QCoreApplication::applicationName());

    auto *fileMenu = menuBar()->addMenu(tr("&File"));

    settingsAction_ = fileMenu->addAction(tr("&Settings..."));
    settingsAction_->setShortcut(QKeySequence::Preferences);
    connect(settingsAction_, &QAction::triggered, this,
            &MainWindow::settingsRequested);

    fileMenu->addSeparator();

    auto *exitAction = fileMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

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

void MainWindow::setSettingsAvailable(bool available)
{
    if (settingsAction_ != nullptr)
    {
        settingsAction_->setEnabled(available);
    }
}

} // namespace keymist::ui
