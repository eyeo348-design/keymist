#pragma once

#include "keymist/commands/CommandContext.h"
#include "keymist/commands/CommandId.h"

#include <QAction>

namespace keymist::commands
{
class CommandRegistry;
}

namespace keymist::ui
{

// Qt adapter for one registered command.
//
// The action does not own the command or implement its behavior. It copies
// presentation metadata and the effective shortcut from the registry, asks the
// registry for dynamic availability and check state, and forwards triggers
// through CommandRegistry::execute(). Failures are reported once at this UI
// boundary and are never converted into success. The registry must outlive the
// action; the action is owned by its Qt parent.
class CommandAction final : public QAction
{
    Q_OBJECT

public:
    CommandAction(commands::CommandRegistry &registry,
                  const commands::CommandId &commandId,
                  commands::CommandContext context,
                  QObject *parent = nullptr);

    [[nodiscard]] const commands::CommandId &commandId() const noexcept
    {
        return commandId_;
    }

    // Updates the context used for future queries and refreshes this action.
    void setContext(commands::CommandContext context);

public slots:
    // Re-reads metadata, effective shortcut, availability, and check state from
    // the registry. Call this only for the command whose state changed; there is
    // no second state source or notification framework in the command domain.
    void refresh();

private slots:
    void executeCommand();

private:
    commands::CommandRegistry *registry_ = nullptr;
    commands::CommandId commandId_;
    commands::CommandContext context_;
};

} // namespace keymist::ui
