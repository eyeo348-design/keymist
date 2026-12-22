#pragma once

#include "keymist/commands/CommandContext.h"
#include "keymist/commands/CommandId.h"

#include <QMainWindow>

#include <vector>

class QMenu;

namespace keymist::commands
{
class CommandRegistry;
}

namespace keymist::ui
{

class CommandAction;

// Minimal top-level window used to verify the Qt 6 Widgets integration. It
// deliberately contains no editor interface; those panels are added in later
// development phases.
//
// The application layer supplies the registry, active command context, and the
// list of commands to expose in the File menu. The window owns the resulting
// QActions through Qt parenting and never implements command behavior itself.
class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(commands::CommandRegistry &registry,
                        commands::CommandContext context,
                        QWidget *parent = nullptr);

    // Creates a QAction derived from the registry and appends it to the File
    // menu. The returned pointer is owned by this window.
    CommandAction *addFileCommand(const commands::CommandId &commandId);

    void addFileSeparator();

    // Refreshes only the action(s) associated with one command after its
    // availability, check state, shortcut, or context changes.
    void refreshCommand(const commands::CommandId &commandId);

private:
    commands::CommandRegistry *registry_ = nullptr;
    commands::CommandContext context_;
    QMenu *fileMenu_ = nullptr;
    std::vector<CommandAction *> commandActions_;
};

} // namespace keymist::ui
