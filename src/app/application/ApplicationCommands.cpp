#include "application/ApplicationCommands.h"

#include "keymist/commands/CommandCategory.h"
#include "keymist/commands/CommandContext.h"
#include "keymist/commands/CommandMetadata.h"
#include "keymist/commands/CommandShortcut.h"
#include "keymist/core/errors/Error.h"

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::app::commands
{

namespace
{

namespace command_system = ::keymist::commands;

command_system::CommandId parseBuiltInId(std::string_view text)
{
    auto parsed = command_system::CommandId::parse(text);

    if (!parsed)
    {
        // A malformed built-in literal is a programming error caught by tests.
        throw std::logic_error("Invalid built-in command identifier");
    }

    return std::move(parsed).value();
}

command_system::CommandMetadata
makeMetadata(const command_system::CommandId &id, std::string_view name,
             std::string_view description,
             command_system::StandardShortcut standardShortcut)
{
    return command_system::CommandMetadata{
        id,
        std::string(name),
        std::string(description),
        command_system::CommandCategory::Application,
        std::nullopt,
        command_system::standardShortcut(standardShortcut),
        command_system::ShortcutScope::Application,
        command_system::CommandContext::application(),
        false,
    };
}

} // namespace

const command_system::CommandId &openSettingsCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("application.settings.open");
    return id;
}

const command_system::CommandId &exitCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("application.exit");
    return id;
}

core::errors::Result<void>
registerApplicationCommands(command_system::CommandRegistry &registry,
                            ApplicationCommandHost &host)
{
    command_system::CommandDefinition settings{
        makeMetadata(openSettingsCommandId(), "Settings...",
                     "Open the application settings dialog.",
                     command_system::StandardShortcut::Preferences),
        [&host](const command_system::CommandContext &) {
            if (host.isSettingsAvailable())
            {
                return command_system::CommandAvailability::available();
            }

            return command_system::CommandAvailability::unavailable(
                "Application settings are unavailable because no configuration "
                "directory could be resolved.");
        },
        [&host]() { return host.openSettings(); },
    };

    const auto settingsRegistered = registry.registerCommand(std::move(settings));

    if (!settingsRegistered)
    {
        return settingsRegistered;
    }

    command_system::CommandDefinition exit{
        makeMetadata(exitCommandId(), "Exit",
                     "Close the main window and exit Keymist.",
                     command_system::StandardShortcut::Quit),
        [](const command_system::CommandContext &) {
            return command_system::CommandAvailability::available();
        },
        [&host]() { return host.exitApplication(); },
    };

    return registry.registerCommand(std::move(exit));
}

} // namespace keymist::app::commands
