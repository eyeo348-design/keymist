#pragma once

#include "keymist/commands/CommandId.h"
#include "keymist/commands/CommandRegistry.h"
#include "keymist/core/errors/Result.h"

namespace keymist::app::commands
{

// Stable identifiers of the application-level commands. These are the only
// commands currently integrated into the real application shell.
[[nodiscard]] const ::keymist::commands::CommandId &
openSettingsCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &exitCommandId();

// The application operations invoked by the registered commands.
//
// The command definitions live in the Qt-independent application layer so they
// can be tested without a GUI. Application implements this host interface using
// its real ConfigurationService, SettingsDialog, and MainWindow. Host methods
// report expected failures with Result instead of throwing.
class ApplicationCommandHost
{
public:
    virtual ~ApplicationCommandHost() = default;

    [[nodiscard]] virtual bool isSettingsAvailable() const noexcept = 0;

    [[nodiscard]] virtual core::errors::Result<void> openSettings() = 0;

    [[nodiscard]] virtual core::errors::Result<void> exitApplication() = 0;
};

// Registers File > Settings and File > Exit in the supplied registry. The
// caller owns the registry and the host, and must keep both alive for as long as
// the commands can be invoked. The host is captured explicitly; there is no
// global service locator.
[[nodiscard]] core::errors::Result<void>
registerApplicationCommands(::keymist::commands::CommandRegistry &registry,
                            ApplicationCommandHost &host);

} // namespace keymist::app::commands
