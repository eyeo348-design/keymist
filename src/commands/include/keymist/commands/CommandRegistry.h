#pragma once

#include "keymist/commands/CommandMetadata.h"
#include "keymist/core/errors/Result.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace keymist::commands
{

// Dynamic availability and check state of one command at a call site.
//
// `isAvailable` controls whether the command may execute. `checked` is
// meaningful only for a command declared checkable and is always false while
// unavailable. `reason` is optional technical detail for logs and UI status
// text.
struct CommandAvailability
{
    bool isAvailable = true;
    bool checked = false;
    std::string reason;

    [[nodiscard]] static constexpr CommandAvailability available()
    {
        return CommandAvailability{};
    }

    [[nodiscard]] static CommandAvailability unavailable(std::string reason)
    {
        return CommandAvailability{false, false, std::move(reason)};
    }
};

// Returns the current availability for a command. The provider must not mutate
// application state. Exceptions are caught by the registry and converted into
// an InternalFailure result.
using CommandAvailabilityProvider =
    std::function<CommandAvailability(const CommandContext &)>;

// Executes a command after the registry has validated context and availability.
// Expected failures are returned as Result; exceptions are caught at the
// registry boundary and converted into InternalFailure.
using CommandHandler = std::function<core::errors::Result<void>()>;

struct CommandDefinition
{
    CommandMetadata metadata;
    CommandAvailabilityProvider availability;
    CommandHandler handler;
};

// Owns the application's command registrations and shortcut bindings.
//
// The registry is owned explicitly by the application composition root and is
// never a global singleton. It is used on one thread at a time (the application
// / GUI thread); it has no locks, which also lets a command handler execute or
// shut down the same registry reentrantly without deadlocking.
//
// Validation order for execute() is: registry open, command exists, required
// context active, availability provider available, then handler execution. A
// failure at any step leaves the handler untouched and is returned as a
// structured Error. Current handlers are plain closures with explicit captured
// dependencies, not stored in a service locator.
class CommandRegistry final
{
public:
    CommandRegistry() = default;
    ~CommandRegistry() = default;

    CommandRegistry(const CommandRegistry &) = delete;
    CommandRegistry &operator=(const CommandRegistry &) = delete;
    CommandRegistry(CommandRegistry &&) = delete;
    CommandRegistry &operator=(CommandRegistry &&) = delete;

    // Registers a command and its optional default shortcut. Duplicate command
    // IDs and same-scope default shortcut conflicts are rejected atomically.
    // A failed registration leaves the registry unchanged.
    [[nodiscard]] core::errors::Result<void>
    registerCommand(CommandDefinition definition);

    [[nodiscard]] bool contains(const CommandId &id) const noexcept;

    [[nodiscard]] core::errors::Result<CommandMetadata>
    metadata(const CommandId &id) const;

    // Identifiers in deterministic lexical order.
    [[nodiscard]] std::vector<CommandId> commandIds() const;

    // Evaluates context requirements and the availability provider without
    // invoking the command. An inactive required context yields a successful
    // result with isAvailable == false and a reason. Unknown commands and closed
    // registries return an error.
    [[nodiscard]] core::errors::Result<CommandAvailability>
    availability(const CommandId &id, const CommandContext &context) const;

    // Validates registry state, context, and availability before calling the
    // handler. Supports repeated, nested, and reentrant calls on the same
    // thread. If a handler calls shutdown(), the in-flight command keeps its
    // own entry alive and returns its result; all subsequent calls fail with
    // CommandRegistryClosed.
    [[nodiscard]] core::errors::Result<void>
    execute(const CommandId &id, const CommandContext &context);

    // Effective shortcut after applying the optional override, or nullopt when
    // the command has no shortcut or is not registered. Also returns nullopt
    // after shutdown.
    [[nodiscard]] std::optional<Shortcut>
    shortcutFor(const CommandId &id) const noexcept;

    // Resolves the winning command for a chord at the given active scope.
    // A narrower binding (Panel > Context > Application) wins when it is active
    // and no broader binding can shadow it at the same scope. Returns nullopt
    // when no binding matches. Resolution is deterministic because same-scope
    // chords are unique by construction.
    [[nodiscard]] std::optional<CommandId>
    findShortcut(const Shortcut &shortcut,
                 ShortcutScope activeScope = ShortcutScope::Application) const;

    // Sets or removes (nullopt) a user shortcut override for one command. The
    // candidate is validated and checked against all other effective bindings
    // at the same scope. On failure the previous binding is unchanged.
    [[nodiscard]] core::errors::Result<void>
    setShortcutOverride(const CommandId &id, std::optional<Shortcut> shortcut);

    // Removes the override for one command, restoring its default shortcut.
    // Fails without changing anything if the restored default would conflict
    // with another effective override at the same scope.
    [[nodiscard]] core::errors::Result<void>
    resetShortcutOverride(const CommandId &id);

    // Removes every override. Defaults were validated during registration, so
    // this cannot introduce a same-scope conflict.
    void resetAllShortcutOverrides() noexcept;

    // Closes the registry and releases all registrations. Safe to call while a
    // handler is executing and safe to call more than once. A closed registry
    // rejects registration, lookup, execution, and override changes.
    void shutdown() noexcept;

    [[nodiscard]] bool isShutdown() const noexcept
    {
        return shutdown_;
    }

private:
    struct Entry
    {
        CommandMetadata metadata;
        CommandAvailabilityProvider availability;
        CommandHandler handler;
    };

    using EntryPtr = std::shared_ptr<const Entry>;

    [[nodiscard]] std::optional<Shortcut>
    effectiveShortcut(const CommandId &id, const Entry &entry) const;

    [[nodiscard]] core::errors::Result<void>
    checkShortcutConflict(const CommandId &id, const Shortcut &shortcut,
                          ShortcutScope scope) const;

    [[nodiscard]] core::errors::Result<CommandAvailability>
    evaluateAvailability(const Entry &entry,
                         const CommandContext &context) const;

    std::map<CommandId, EntryPtr> entries_;
    // Presence with a nullopt value means "explicitly unbound"; absence means
    // "use the command's default shortcut".
    std::map<CommandId, std::optional<Shortcut>> shortcutOverrides_;
    bool shutdown_ = false;
};

} // namespace keymist::commands
