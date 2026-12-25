#include "keymist/ui/MainWindow.h"

#include "keymist/ui/CommandAction.h"
#include "keymist/ui/Icons.h"
#include "keymist/ui/Workspace.h"

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QFrame>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QSize>
#include <QSizePolicy>
#include <QStatusBar>
#include <QString>
#include <QToolBar>
#include <QWidget>

#include <stdexcept>
#include <string>
#include <utility>

namespace keymist::ui
{

MainWindow::MainWindow(commands::CommandRegistry &registry,
                       commands::CommandContext context, QWidget *parent)
    : QMainWindow(parent), registry_(&registry), context_(context)
{
    setObjectName(QStringLiteral("keymistMainWindow"));
    setWindowIcon(icon(IconName::Application));

    // A sensible initial desktop size with a conservative minimum so the
    // default dock layout remains usable while the window is resized.
    resize(1280, 800);
    setMinimumSize(960, 600);

    createMenus();
    createHeaderBar();
    createMainToolBar();
    createWorkspace();
    createStatusBar();
    retranslateUi();
}

MainWindow::~MainWindow() = default;

void MainWindow::createMenus()
{
    auto *bar = menuBar();
    bar->setObjectName(QStringLiteral("mainMenuBar"));

    fileMenu_ = bar->addMenu(QString());
    fileMenu_->setObjectName(QStringLiteral("fileMenu"));
    editMenu_ = bar->addMenu(QString());
    editMenu_->setObjectName(QStringLiteral("editMenu"));
    viewMenu_ = bar->addMenu(QString());
    viewMenu_->setObjectName(QStringLiteral("viewMenu"));
    playbackMenu_ = bar->addMenu(QString());
    playbackMenu_->setObjectName(QStringLiteral("playbackMenu"));
    toolsMenu_ = bar->addMenu(QString());
    toolsMenu_->setObjectName(QStringLiteral("toolsMenu"));
    helpMenu_ = bar->addMenu(QString());
    helpMenu_->setObjectName(QStringLiteral("helpMenu"));
}

void MainWindow::createHeaderBar()
{
    headerBar_ = new QToolBar(this);
    headerBar_->setObjectName(QStringLiteral("keymistHeaderBar"));
    headerBar_->setMovable(false);
    headerBar_->setFloatable(false);
    headerBar_->setAllowedAreas(Qt::TopToolBarArea);
    headerBar_->setContextMenuPolicy(Qt::PreventContextMenu);
    headerBar_->setIconSize(QSize(20, 20));
    addToolBar(Qt::TopToolBarArea, headerBar_);

    auto *brandIcon = new QLabel(headerBar_);
    brandIcon->setObjectName(QStringLiteral("brandIcon"));
    brandIcon->setPixmap(icon(IconName::Application).pixmap(QSize(20, 20)));
    brandIcon->setAlignment(Qt::AlignCenter);
    brandIcon->setAccessibleName(tr("Keymist"));
    headerBar_->addWidget(brandIcon);

    brandLabel_ = new QLabel(headerBar_);
    brandLabel_->setObjectName(QStringLiteral("brandLabel"));
    brandLabel_->setTextFormat(Qt::PlainText);
    headerBar_->addWidget(brandLabel_);

    auto *separator = new QFrame(headerBar_);
    separator->setObjectName(QStringLiteral("verticalSeparator"));
    separator->setFrameShape(QFrame::NoFrame);
    separator->setFixedWidth(1);
    separator->setFixedHeight(18);
    headerBar_->addWidget(separator);

    projectTitleLabel_ = new QLabel(headerBar_);
    projectTitleLabel_->setObjectName(QStringLiteral("projectTitleLabel"));
    projectTitleLabel_->setTextFormat(Qt::PlainText);
    projectTitleLabel_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    headerBar_->addWidget(projectTitleLabel_);

    unsavedIndicator_ = new QLabel(headerBar_);
    unsavedIndicator_->setObjectName(QStringLiteral("unsavedIndicator"));
    unsavedIndicator_->setTextFormat(Qt::PlainText);
    headerBar_->addWidget(unsavedIndicator_);

    auto *spacer = new QWidget(headerBar_);
    spacer->setObjectName(QStringLiteral("headerSpacer"));
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    headerBar_->addWidget(spacer);
}

void MainWindow::createMainToolBar()
{
    mainToolBar_ = new QToolBar(this);
    mainToolBar_->setObjectName(QStringLiteral("mainToolBar"));
    mainToolBar_->setMovable(false);
    mainToolBar_->setFloatable(false);
    mainToolBar_->setAllowedAreas(Qt::TopToolBarArea);
    mainToolBar_->setToolButtonStyle(Qt::ToolButtonIconOnly);
    mainToolBar_->setIconSize(QSize(24, 24));
    addToolBar(Qt::TopToolBarArea, mainToolBar_);
}

void MainWindow::createWorkspace()
{
    workspace_ = std::make_unique<Workspace>(*this, this);

    const auto registered = workspace_->registerDefaultPanels();
    if (!registered)
    {
        throw std::runtime_error(
            std::string("Cannot create the default workspace panels: ") +
            std::string(registered.error().message()));
    }
}

void MainWindow::createStatusBar()
{
    auto *bar = statusBar();
    bar->setObjectName(QStringLiteral("mainStatusBar"));
    bar->setSizeGripEnabled(true);

    applicationStatusLabel_ = new QLabel(bar);
    applicationStatusLabel_->setObjectName(QStringLiteral("statusApplication"));
    applicationStatusLabel_->setTextFormat(Qt::PlainText);
    bar->addWidget(applicationStatusLabel_);

    projectStatusLabel_ = new QLabel(bar);
    projectStatusLabel_->setObjectName(QStringLiteral("statusProject"));
    projectStatusLabel_->setTextFormat(Qt::PlainText);
    bar->addWidget(projectStatusLabel_, 1);

    backgroundStatusLabel_ = new QLabel(bar);
    backgroundStatusLabel_->setObjectName(QStringLiteral("statusBackground"));
    backgroundStatusLabel_->setTextFormat(Qt::PlainText);
    bar->addPermanentWidget(backgroundStatusLabel_);

    notificationLabel_ = new QLabel(bar);
    notificationLabel_->setObjectName(QStringLiteral("statusNotification"));
    notificationLabel_->setTextFormat(Qt::PlainText);
    bar->addPermanentWidget(notificationLabel_);
}

QMenu *MainWindow::menuFor(MainMenu menu) const noexcept
{
    switch (menu)
    {
    case MainMenu::File:
        return fileMenu_;
    case MainMenu::Edit:
        return editMenu_;
    case MainMenu::View:
        return viewMenu_;
    case MainMenu::Playback:
        return playbackMenu_;
    case MainMenu::Tools:
        return toolsMenu_;
    case MainMenu::Help:
        return helpMenu_;
    }

    return nullptr;
}

QMenu *MainWindow::menu(MainMenu menu) const noexcept
{
    return menuFor(menu);
}

QMenu *MainWindow::openRecentMenu()
{
    if (openRecentMenu_ == nullptr && fileMenu_ != nullptr)
    {
        openRecentMenu_ = new QMenu(tr("Open Recent"), fileMenu_);
        openRecentMenu_->setObjectName(QStringLiteral("openRecentMenu"));
        fileMenu_->addMenu(openRecentMenu_);

        openRecentPlaceholderAction_ =
            openRecentMenu_->addAction(tr("No recent projects"));
        openRecentPlaceholderAction_->setEnabled(false);
    }

    return openRecentMenu_;
}

QMenu *MainWindow::workspacesMenu()
{
    if (workspacesMenu_ == nullptr && viewMenu_ != nullptr)
    {
        workspacesMenu_ = new QMenu(tr("Workspaces"), viewMenu_);
        workspacesMenu_->setObjectName(QStringLiteral("workspacesMenu"));
        viewMenu_->addMenu(workspacesMenu_);
    }

    return workspacesMenu_;
}

QMenu *MainWindow::panelsMenu()
{
    if (panelsMenu_ == nullptr && viewMenu_ != nullptr)
    {
        panelsMenu_ = new QMenu(tr("Show/Hide Panels"), viewMenu_);
        panelsMenu_->setObjectName(QStringLiteral("panelsMenu"));
        viewMenu_->addMenu(panelsMenu_);
    }

    return panelsMenu_;
}

QMenu *MainWindow::zoomMenu()
{
    if (zoomMenu_ == nullptr && viewMenu_ != nullptr)
    {
        zoomMenu_ = new QMenu(tr("Zoom Controls"), viewMenu_);
        zoomMenu_->setObjectName(QStringLiteral("zoomMenu"));
        viewMenu_->addMenu(zoomMenu_);
    }

    return zoomMenu_;
}

QToolBar *MainWindow::headerBar() const noexcept
{
    return headerBar_;
}

QToolBar *MainWindow::mainToolBar() const noexcept
{
    return mainToolBar_;
}

CommandAction *
MainWindow::createCommandAction(const commands::CommandId &commandId)
{
    auto *action = new CommandAction(*registry_, commandId, context_, this);
    commandActions_.push_back(action);
    return action;
}

CommandAction *MainWindow::addFileCommand(const commands::CommandId &commandId)
{
    return addMenuCommand(MainMenu::File, commandId);
}

void MainWindow::addFileSeparator()
{
    addMenuSeparator(MainMenu::File);
}

CommandAction *MainWindow::addMenuCommand(MainMenu menu,
                                          const commands::CommandId &commandId)
{
    CommandAction *action = createCommandAction(commandId);

    if (QMenu *target = menuFor(menu))
    {
        target->addAction(action);
    }

    return action;
}

CommandAction *
MainWindow::addMenuSubmenuCommand(QMenu *submenu,
                                  const commands::CommandId &commandId)
{
    CommandAction *action = createCommandAction(commandId);

    if (submenu != nullptr)
    {
        submenu->addAction(action);
    }

    return action;
}

void MainWindow::addMenuSeparator(MainMenu menu)
{
    if (QMenu *target = menuFor(menu))
    {
        target->addSeparator();
    }
}

CommandAction *
MainWindow::addToolBarCommand(const commands::CommandId &commandId)
{
    CommandAction *action = createCommandAction(commandId);

    if (mainToolBar_ != nullptr)
    {
        mainToolBar_->addAction(action);
    }

    return action;
}

void MainWindow::addToolBarSeparator()
{
    if (mainToolBar_ != nullptr)
    {
        mainToolBar_->addSeparator();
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

void MainWindow::refreshAllCommands()
{
    for (CommandAction *action : commandActions_)
    {
        if (action != nullptr)
        {
            action->refresh();
        }
    }
}

Workspace &MainWindow::workspace() noexcept
{
    return *workspace_;
}

const Workspace &MainWindow::workspace() const noexcept
{
    return *workspace_;
}

QByteArray MainWindow::saveWorkspaceLayout() const
{
    return workspace_ == nullptr ? QByteArray() : workspace_->saveLayout();
}

bool MainWindow::restoreWorkspaceLayout(const QByteArray &state)
{
    if (workspace_ == nullptr)
    {
        return false;
    }

    const bool restored = workspace_->restoreLayout(state);
    refreshAllCommands();
    return restored;
}

void MainWindow::resetWorkspace()
{
    if (workspace_ != nullptr)
    {
        workspace_->resetLayout();
    }

    refreshAllCommands();
}

void MainWindow::applyDefaultWorkspaceSizes()
{
    if (workspace_ != nullptr)
    {
        workspace_->applyDefaultSizes();
    }
}

void MainWindow::setProjectDisplay(const QString &title, bool hasUnsavedChanges)
{
    projectTitle_ = title;
    hasUnsavedChanges_ = hasUnsavedChanges;
    applyProjectPresentation();
}

QString MainWindow::projectTitle() const
{
    return projectTitle_.isEmpty() ? tr("No Project") : projectTitle_;
}

bool MainWindow::hasUnsavedChanges() const noexcept
{
    return hasUnsavedChanges_;
}

void MainWindow::applyProjectPresentation()
{
    if (projectTitleLabel_ == nullptr || unsavedIndicator_ == nullptr ||
        projectStatusLabel_ == nullptr)
    {
        return;
    }

    const QString displayTitle =
        projectTitle_.isEmpty() ? tr("No Project") : projectTitle_;
    projectTitleLabel_->setText(displayTitle);
    projectTitleLabel_->setAccessibleName(tr("Project title"));
    projectTitleLabel_->setAccessibleDescription(displayTitle);

    unsavedIndicator_->setText(tr("Unsaved changes"));
    unsavedIndicator_->setAccessibleName(tr("Unsaved changes"));
    unsavedIndicator_->setVisible(hasUnsavedChanges_);

    if (projectTitle_.isEmpty())
    {
        setWindowTitle(tr("Keymist"));
        projectStatusLabel_->setText(tr("No Project"));
    }
    else
    {
        setWindowTitle(tr("%1 - Keymist").arg(projectTitle_));

        if (hasUnsavedChanges_)
        {
            projectStatusLabel_->setText(
                tr("Project: %1 (unsaved changes)").arg(projectTitle_));
        }
        else
        {
            projectStatusLabel_->setText(tr("Project: %1").arg(projectTitle_));
        }
    }

    projectStatusLabel_->setAccessibleName(tr("Project status"));
    projectStatusLabel_->setAccessibleDescription(projectStatusLabel_->text());
}

void MainWindow::retranslateUi()
{
    setAccessibleName(tr("Keymist"));

    if (fileMenu_ != nullptr)
    {
        fileMenu_->setTitle(tr("&File"));
    }
    if (editMenu_ != nullptr)
    {
        editMenu_->setTitle(tr("&Edit"));
    }
    if (viewMenu_ != nullptr)
    {
        viewMenu_->setTitle(tr("&View"));
    }
    if (playbackMenu_ != nullptr)
    {
        playbackMenu_->setTitle(tr("&Playback"));
    }
    if (toolsMenu_ != nullptr)
    {
        toolsMenu_->setTitle(tr("&Tools"));
    }
    if (helpMenu_ != nullptr)
    {
        helpMenu_->setTitle(tr("&Help"));
    }

    if (openRecentMenu_ != nullptr)
    {
        openRecentMenu_->setTitle(tr("Open Recent"));
    }
    if (openRecentPlaceholderAction_ != nullptr)
    {
        openRecentPlaceholderAction_->setText(tr("No recent projects"));
    }
    if (workspacesMenu_ != nullptr)
    {
        workspacesMenu_->setTitle(tr("Workspaces"));
    }
    if (panelsMenu_ != nullptr)
    {
        panelsMenu_->setTitle(tr("Show/Hide Panels"));
    }
    if (zoomMenu_ != nullptr)
    {
        zoomMenu_->setTitle(tr("Zoom Controls"));
    }

    if (headerBar_ != nullptr)
    {
        headerBar_->setWindowTitle(tr("Keymist"));
    }
    if (mainToolBar_ != nullptr)
    {
        mainToolBar_->setWindowTitle(tr("Main Toolbar"));
    }
    if (brandLabel_ != nullptr)
    {
        brandLabel_->setText(tr("Keymist"));
        brandLabel_->setAccessibleName(tr("Keymist"));
    }

    if (applicationStatusLabel_ != nullptr)
    {
        applicationStatusLabel_->setText(tr("Ready"));
        applicationStatusLabel_->setAccessibleName(tr("Application status"));
    }
    if (backgroundStatusLabel_ != nullptr)
    {
        backgroundStatusLabel_->setText(tr("No background operations"));
        backgroundStatusLabel_->setAccessibleName(tr("Background operations"));
    }
    if (notificationLabel_ != nullptr)
    {
        notificationLabel_->setText(tr("No notifications"));
        notificationLabel_->setAccessibleName(tr("Notification area"));
    }

    applyProjectPresentation();

    if (workspace_ != nullptr)
    {
        workspace_->retranslateUi();
    }

    refreshAllCommands();
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event != nullptr && event->type() == QEvent::LanguageChange)
    {
        retranslateUi();
    }

    QMainWindow::changeEvent(event);
}

} // namespace keymist::ui
