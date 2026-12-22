#include "keymist/commands/CommandRegistry.h"

#include "keymist/commands/CommandShortcut.h"
#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorHandler.h"

#include <exception>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::commands
{

namespace
{

core::errors::Error commandError(core::errors::ErrorCode code,
                                 std::string message,
                                 std::string detail = {})
{
    core::errors::Error error =
        core::errors::makeError(code, core::errors::ErrorCategory::Command,
                                std::move(message))
            .withModule("commands");

    if (!detail.empty())
    {
        error = error.withDetail(std::move(detail));
    }

    return error;
}

core::errors::Result<void>
invalidDefinition(std::string_view detail)
{
    return core::errors::Result<void>::failure(
        commandError(core::errors::ErrorCode::InvalidArgument,
                     "Invalid command definition", std::string(detail)));
}

std::string quoteCommandId(const CommandId &id)
{
    std::string result;
    result.reserve(id.value().size() + 2);
    result.push_back('\'');
    result.append(id.value());
    result.push_back('\'');
    return result;
}

std::string_view scopeName(ShortcutScope scope) noexcept
{
    switch (scope)
    {
    case ShortcutScope::Application:
        return "Application";
    case ShortcutScope::Context:
        return "Context";
    case ShortcutScope::Panel:
        return "Panel";
    }

    return "Unknown";
}

} // namespace

core::errors::Result<void>
CommandRegistry::registerCommand(CommandDefinition definition)
{
    if (shutdown_)
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandRegistryClosed,
                         "Cannot register a command after the registry was "
                         "shut down"));
    }

    const CommandId &id = definition.metadata.id;

    if (entries_.find(id) != entries_.end())
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandAlreadyRegistered,
                         "Command is already registered",
                         "command " + quoteCommandId(id)));
    }

    if (definition.metadata.name.empty())
    {
        return invalidDefinition("the command name is empty");
    }

    if (definition.metadata.description.empty())
    {
        return invalidDefinition("the command description is empty");
    }

    if (!isKnownCommandCategory(definition.metadata.category))
    {
        return invalidDefinition("the command category is unknown");
    }

    if (!isKnownShortcutScope(definition.metadata.shortcutScope))
    {
        return invalidDefinition("the shortcut scope is unknown");
    }

    if (!definition.handler)
    {
        return invalidDefinition("the command has no handler");
    }

    if (definition.metadata.defaultShortcut &&
        !definition.metadata.defaultShortcut->isValid())
    {
        return invalidDefinition("the default shortcut is invalid");
    }

    if (definition.metadata.defaultShortcut)
    {
        const auto conflict = checkShortcutConflict(
            id, *definition.metadata.defaultShortcut,
            definition.metadata.shortcutScope);

        if (!conflict)
        {
            return conflict;
        }
    }

    auto entry = std::make_shared<Entry>(Entry{
        std::move(definition.metadata),
        std::move(definition.availability),
        std::move(definition.handler),
    });

    // Take the key from the entry itself: `id` refers into the metadata that
    // was just moved from and must not be used after this point.
    entries_.emplace(entry->metadata.id, std::move(entry));

    return core::errors::Result<void>::success();
}

bool CommandRegistry::contains(const CommandId &id) const noexcept
{
    return !shutdown_ && entries_.find(id) != entries_.end();
}

core::errors::Result<CommandMetadata>
CommandRegistry::metadata(const CommandId &id) const
{
    if (shutdown_)
    {
        return core::errors::Result<CommandMetadata>::failure(
            commandError(core::errors::ErrorCode::CommandRegistryClosed,
                         "The command registry is closed"));
    }

    const auto entry = entries_.find(id);

    if (entry == entries_.end())
    {
        return core::errors::Result<CommandMetadata>::failure(
            commandError(core::errors::ErrorCode::CommandNotFound,
                         "Command is not registered",
                         "command " + quoteCommandId(id)));
    }

    return core::errors::Result<CommandMetadata>::success(
        entry->second->metadata);
}

std::vector<CommandId> CommandRegistry::commandIds() const
{
    std::vector<CommandId> result;
    result.reserve(entries_.size());

    for (const auto &[id, entry] : entries_)
    {
        (void)entry;
        result.push_back(id);
    }

    return result;
}

core::errors::Result<CommandAvailability>
CommandRegistry::evaluateAvailability(const Entry &entry,
                                      const CommandContext &context) const
{
    if (!context.satisfies(entry.metadata.requiredContext))
    {
        return core::errors::Result<CommandAvailability>::success(
            CommandAvailability::unavailable(
                "The required command context is not active"));
    }

    CommandAvailability result = CommandAvailability::available();

    if (entry.availability)
    {
        try
        {
            result = entry.availability(context);
        }
        catch (...)
        {
            return core::errors::Result<CommandAvailability>::failure(
                core::errors::fromException(std::current_exception())
                    .withModule("commands")
                    .withContext("while querying command availability"));
        }
    }

    if (!result.isAvailable)
    {
        result.checked = false;

        if (result.reason.empty())
        {
            result.reason = "The command is unavailable";
        }

        return core::errors::Result<CommandAvailability>::success(
            std::move(result));
    }

    if (!entry.metadata.checkable)
    {
        result.checked = false;
    }

    return core::errors::Result<CommandAvailability>::success(
        std::move(result));
}

core::errors::Result<CommandAvailability>
CommandRegistry::availability(const CommandId &id,
                              const CommandContext &context) const
{
    if (shutdown_)
    {
        return core::errors::Result<CommandAvailability>::failure(
            commandError(core::errors::ErrorCode::CommandRegistryClosed,
                         "The command registry is closed"));
    }

    const auto entry = entries_.find(id);

    if (entry == entries_.end())
    {
        return core::errors::Result<CommandAvailability>::failure(
            commandError(core::errors::ErrorCode::CommandNotFound,
                         "Command is not registered",
                         "command " + quoteCommandId(id)));
    }

    return evaluateAvailability(*entry->second, context);
}

core::errors::Result<void>
CommandRegistry::execute(const CommandId &id, const CommandContext &context)
{
    if (shutdown_)
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandRegistryClosed,
                         "Cannot execute a command after the registry was "
                         "shut down",
                         "command " + quoteCommandId(id)));
    }

    const auto entryIt = entries_.find(id);

    if (entryIt == entries_.end())
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandNotFound,
                         "Command is not registered",
                         "command " + quoteCommandId(id)));
    }

    // Keep the entry alive if the handler unregisters or shuts down the
    // registry, or invokes another command reentrantly.
    const EntryPtr entry = entryIt->second;
    const std::string contextNote =
        "while executing command " + quoteCommandId(id);

    if (!context.satisfies(entry->metadata.requiredContext))
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandInvalidContext,
                         "Command cannot run in the current context",
                         contextNote));
    }

    const auto availabilityResult = evaluateAvailability(*entry, context);

    if (!availabilityResult)
    {
        return core::errors::Result<void>::failure(
            availabilityResult.error().withContext(contextNote));
    }

    if (!availabilityResult.value().isAvailable)
    {
        std::string detail = contextNote;

        if (!availabilityResult.value().reason.empty())
        {
            detail.append(": ");
            detail.append(availabilityResult.value().reason);
        }

        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandUnavailable,
                         "Command is unavailable", std::move(detail)));
    }

    try
    {
        auto result = entry->handler();

        if (!result)
        {
            return core::errors::Result<void>::failure(
                result.error().withContext(contextNote));
        }

        return core::errors::Result<void>::success();
    }
    catch (...)
    {
        return core::errors::Result<void>::failure(
            core::errors::fromException(std::current_exception())
                .withModule("commands")
                .withContext(contextNote));
    }
}

std::optional<Shortcut>
CommandRegistry::effectiveShortcut(const CommandId &id,
                                   const Entry &entry) const
{
    const auto overrideIt = shortcutOverrides_.find(id);

    if (overrideIt != shortcutOverrides_.end())
    {
        return overrideIt->second;
    }

    return entry.metadata.defaultShortcut;
}

std::optional<Shortcut>
CommandRegistry::shortcutFor(const CommandId &id) const noexcept
{
    if (shutdown_)
    {
        return std::nullopt;
    }

    const auto entry = entries_.find(id);

    if (entry == entries_.end())
    {
        return std::nullopt;
    }

    return effectiveShortcut(id, *entry->second);
}

core::errors::Result<void>
CommandRegistry::checkShortcutConflict(const CommandId &id,
                                       const Shortcut &shortcut,
                                       ShortcutScope scope) const
{
    for (const auto &[otherId, otherEntry] : entries_)
    {
        if (otherId == id)
        {
            continue;
        }

        const std::optional<Shortcut> other =
            effectiveShortcut(otherId, *otherEntry);

        if (!other || !(*other == shortcut))
        {
            continue;
        }

        if (otherEntry->metadata.shortcutScope != scope)
        {
            continue;
        }

        return core::errors::Result<void>::failure(
            commandError(
                core::errors::ErrorCode::CommandShortcutConflict,
                "Shortcut conflicts with another command",
                "shortcut '" + formatShortcut(shortcut) + "' at scope '" +
                    std::string(scopeName(scope)) + "' is already assigned to " +
                    quoteCommandId(otherId)));
    }

    return core::errors::Result<void>::success();
}

std::optional<CommandId>
CommandRegistry::findShortcut(const Shortcut &shortcut,
                              ShortcutScope activeScope) const
{
    if (shutdown_ || !shortcut.isValid())
    {
        return std::nullopt;
    }

    const int activeRank = shortcutScopeRank(activeScope);
    int bestRank = -1;
    std::optional<CommandId> best;

    for (const auto &[id, entry] : entries_)
    {
        const int rank = shortcutScopeRank(entry->metadata.shortcutScope);

        if (rank > activeRank)
        {
            continue;
        }

        const std::optional<Shortcut> effective = effectiveShortcut(id, *entry);

        if (!effective || !(*effective == shortcut))
        {
            continue;
        }

        if (rank > bestRank)
        {
            bestRank = rank;
            best = id;
        }
    }

    return best;
}

core::errors::Result<void>
CommandRegistry::setShortcutOverride(const CommandId &id,
                                     std::optional<Shortcut> shortcut)
{
    if (shutdown_)
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandRegistryClosed,
                         "Cannot change shortcuts after the registry was "
                         "shut down",
                         "command " + quoteCommandId(id)));
    }

    const auto entry = entries_.find(id);

    if (entry == entries_.end())
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandNotFound,
                         "Command is not registered",
                         "command " + quoteCommandId(id)));
    }

    if (shortcut && !shortcut->isValid())
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::InvalidArgument,
                         "Shortcut override is invalid",
                         "command " + quoteCommandId(id)));
    }

    if (shortcut)
    {
        const auto conflict =
            checkShortcutConflict(id, *shortcut,
                                  entry->second->metadata.shortcutScope);

        if (!conflict)
        {
            return conflict;
        }
    }

    shortcutOverrides_[id] = shortcut;
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
CommandRegistry::resetShortcutOverride(const CommandId &id)
{
    if (shutdown_)
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandRegistryClosed,
                         "Cannot reset shortcuts after the registry was shut "
                         "down",
                         "command " + quoteCommandId(id)));
    }

    const auto entry = entries_.find(id);

    if (entry == entries_.end())
    {
        return core::errors::Result<void>::failure(
            commandError(core::errors::ErrorCode::CommandNotFound,
                         "Command is not registered",
                         "command " + quoteCommandId(id)));
    }

    const auto overrideIt = shortcutOverrides_.find(id);

    if (overrideIt == shortcutOverrides_.end())
    {
        return core::errors::Result<void>::success();
    }

    if (entry->second->metadata.defaultShortcut)
    {
        const auto conflict = checkShortcutConflict(
            id, *entry->second->metadata.defaultShortcut,
            entry->second->metadata.shortcutScope);

        if (!conflict)
        {
            return conflict;
        }
    }

    shortcutOverrides_.erase(overrideIt);
    return core::errors::Result<void>::success();
}

void CommandRegistry::resetAllShortcutOverrides() noexcept
{
    shortcutOverrides_.clear();
}

void CommandRegistry::shutdown() noexcept
{
    shutdown_ = true;
    entries_.clear();
    shortcutOverrides_.clear();
}

} // namespace keymist::commands
