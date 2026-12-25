#pragma once

#include "keymist/commands/CommandContext.h"
#include "keymist/commands/CommandId.h"

#include <QByteArray>
#include <QMainWindow>
#include <QString>

#include <memory>
#include <vector>

class QAction;
class QEvent;
class QLabel;
class QMenu;
class QToolBar;

namespace keymist::commands
{
class CommandRegistry;
}

namespace keymist::ui
{

class CommandAction;
class Workspace;

// Top-level application menus populated by the composition root. Menu order
// follows this enumeration and is fixed by the window shell.
enum class MainMenu
{
    File,
    Edit,
    View,
    Playback,
    Tools,
    Help,
};

// Main Keymist window shell.
//
// The window owns presentation only: header identity, menus, the main toolbar,
// the dock workspace, and the status bar. Commands are added by the
// application composition root as registry-backed CommandAction instances, so
// behavior, shortcuts, and availability stay in the command system instead of
// the window. The window never opens settings storage or mutates projects.
class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(commands::CommandRegistry &registry,
                        commands::CommandContext context,
                        QWidget *parent = nullptr);
    ~MainWindow() override;

    MainWindow(const MainWindow &) = delete;
    MainWindow &operator=(const MainWindow &) = delete;
    MainWindow(MainWindow &&) = delete;
    MainWindow &operator=(MainWindow &&) = delete;

    // File-menu helpers retained for the minimal window integration and tests.
    // The returned action is owned by this window.
    CommandAction *addFileCommand(const commands::CommandId &commandId);
    void addFileSeparator();

    // Adds a registry-backed action to one of the fixed top-level menus or to
    // the main toolbar. Each call creates one QAction adapter; adding the same
    // command to several places shares the single registry handler.
    CommandAction *addMenuCommand(MainMenu menu,
                                  const commands::CommandId &commandId);
    CommandAction *addMenuSubmenuCommand(QMenu *submenu,
                                         const commands::CommandId &commandId);
    void addMenuSeparator(MainMenu menu);
    CommandAction *addToolBarCommand(const commands::CommandId &commandId);
    void addToolBarSeparator();

    // Menu and toolbar accessors. Open Recent, Workspaces, Show/Hide Panels,
    // and Zoom Controls submenus are attached to their parent menu the first
    // time the accessor is called, so callers control their position.
    [[nodiscard]] QMenu *menu(MainMenu menu) const noexcept;
    [[nodiscard]] QMenu *openRecentMenu();
    [[nodiscard]] QMenu *workspacesMenu();
    [[nodiscard]] QMenu *panelsMenu();
    [[nodiscard]] QMenu *zoomMenu();
    [[nodiscard]] QToolBar *headerBar() const noexcept;
    [[nodiscard]] QToolBar *mainToolBar() const noexcept;

    // Refreshes only the actions associated with one command, or every action
    // after a broad state change such as a language change or workspace reset.
    void refreshCommand(const commands::CommandId &commandId);
    void refreshAllCommands();

    // Dockable panel workspace owned by this window.
    [[nodiscard]] Workspace &workspace() noexcept;
    [[nodiscard]] const Workspace &workspace() const noexcept;

    // Workspace layout persistence helpers. Invalid or incompatible layout
    // bytes reset to the documented default arrangement and return false.
    [[nodiscard]] QByteArray saveWorkspaceLayout() const;
    [[nodiscard]] bool restoreWorkspaceLayout(const QByteArray &state);
    void resetWorkspace();
    void applyDefaultWorkspaceSizes();

    // Project identity shown in the header and current-project status area.
    // An empty title is displayed as the translated "No Project" placeholder.
    // The unsaved-changes indicator is visible only when hasUnsavedChanges is
    // true.
    void setProjectDisplay(const QString &title, bool hasUnsavedChanges);
    [[nodiscard]] QString projectTitle() const;
    [[nodiscard]] bool hasUnsavedChanges() const noexcept;

    // Reapplies translated titles, labels, and command metadata after a
    // language change. Public so the composition root can invoke it explicitly.
    void retranslateUi();

protected:
    void changeEvent(QEvent *event) override;

private:
    void createMenus();
    void createHeaderBar();
    void createMainToolBar();
    void createWorkspace();
    void createStatusBar();
    void applyProjectPresentation();

    [[nodiscard]] QMenu *menuFor(MainMenu menu) const noexcept;
    [[nodiscard]] CommandAction *
    createCommandAction(const commands::CommandId &commandId);

    commands::CommandRegistry *registry_ = nullptr;
    commands::CommandContext context_;
    std::unique_ptr<Workspace> workspace_;

    QToolBar *headerBar_ = nullptr;
    QToolBar *mainToolBar_ = nullptr;
    QMenu *fileMenu_ = nullptr;
    QMenu *editMenu_ = nullptr;
    QMenu *viewMenu_ = nullptr;
    QMenu *playbackMenu_ = nullptr;
    QMenu *toolsMenu_ = nullptr;
    QMenu *helpMenu_ = nullptr;
    QMenu *openRecentMenu_ = nullptr;
    QMenu *workspacesMenu_ = nullptr;
    QMenu *panelsMenu_ = nullptr;
    QMenu *zoomMenu_ = nullptr;

    QLabel *brandLabel_ = nullptr;
    QLabel *projectTitleLabel_ = nullptr;
    QLabel *unsavedIndicator_ = nullptr;
    QLabel *applicationStatusLabel_ = nullptr;
    QLabel *projectStatusLabel_ = nullptr;
    QLabel *backgroundStatusLabel_ = nullptr;
    QLabel *notificationLabel_ = nullptr;
    QAction *openRecentPlaceholderAction_ = nullptr;

    QString projectTitle_;
    bool hasUnsavedChanges_ = false;
    std::vector<CommandAction *> commandActions_;
};

} // namespace keymist::ui
