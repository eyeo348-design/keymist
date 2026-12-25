# Command system

Keymist has a small, Qt-independent command system for user-invokable
application operations. A command has a stable identifier, presentation
metadata, optional check state, a required application context, dynamic
availability, and an optional structured shortcut. The application composition
root owns the single `CommandRegistry`; the Qt Widgets layer adapts registry
entries into `QAction`s and never implements or owns command behavior.

This document describes the implemented design. For surrounding module
boundaries, see [Architecture overview](overview.md) and
[Project structure](PROJECT_STRUCTURE.md). For lifecycle integration, see
[Application lifecycle](APPLICATION_LIFECYCLE.md). For application-service
boundaries and the command-to-service delegation pattern, see
[Application services](APPLICATION_SERVICES.md). For error values see
[Error handling](ERROR_HANDLING.md).

## 1. Scope and current integration

Implemented commands are limited to real operations that exist in the
application today:

| Command ID | Metadata name | Behavior | Default shortcut |
| --- | --- | --- | --- |
| `application.settings.open` | `Settings...` | Opens the existing modal `SettingsDialog` through `Application::openSettings()` | Platform Preferences: `Ctrl+,` on Windows/Linux, `Cmd+,` on macOS |
| `application.exit` | `Exit` | Closes the main window through `Application::exitApplication()` | Platform Quit: `Ctrl+Q` on Windows/Linux, `Cmd+Q` on macOS |

Both commands require the `Application` context. The Settings command reports
unavailable when the configuration service could not be created because no
configuration directory is available. The Exit command is always available
while the application window exists.

Deliberately not implemented: commands for project editing, media import,
playback, rendering, export, trimming, or any other user-facing operation that
does not exist yet. Project-session, media-import, and sequence-level timeline
application services exist, but no project/media/timeline commands are
registered because those UI workflows do not exist yet. There are also no
placeholder commands and no shortcut customization UI.

## 2. Architecture and ownership

| Component | Location | Responsibility |
| --- | --- | --- |
| `keymist_commands` | `src/commands/` | Qt-free command library: IDs, metadata, contexts, shortcut values/formatting, registry, validation, and execution. |
| `ApplicationCommandHost` | `src/app/application/ApplicationCommands.h/.cpp` | Small interface through which application commands invoke real operations owned by `Application`. |
| `Application` | `src/app/application/Application.h/.cpp` | Owns the single `CommandRegistry` and host callbacks; registers application commands during startup and shuts the registry down during cleanup. |
| `CommandAction` | `src/ui/include/keymist/ui/CommandAction.h`, `src/ui/src/CommandAction.cpp` | Qt adapter: one `QAction` that reads metadata, shortcut, availability, and check state from the registry and dispatches triggers to `CommandRegistry::execute()`. |
| `MainWindow` | `src/ui/include/keymist/ui/MainWindow.h/.cpp` | Owns the `CommandAction` objects added to the File menu and offers targeted refresh by command ID. |

Dependency direction:

```text
keymist (application executable)
  -> keymist_ui (Qt Widgets presentation adapter)
       -> keymist_commands (Qt-free)
            -> keymist_core (errors, logging foundations)
       -> keymist_application (Qt-free contracts, including ApplicationSettingsGateway)
  -> keymist_lifecycle (Qt-free application commands and host interface)
       -> keymist_commands
       -> keymist_core
  -> keymist_configuration (Qt Core infrastructure adapter; not linked by keymist_ui)
       -> keymist_application
       -> Qt6::Core (private)
```

Rules:

- `keymist_commands` has no Qt dependency and no knowledge of widgets,
  `QAction`, menus, or settings files.
- `Application` explicitly owns `std::unique_ptr<CommandRegistry>` and passes
  it by reference to `MainWindow`. There is no global command registry, singleton
  accessor, service locator, or dependency-injection container.
- `CommandAction` does not own the registry or implement behavior. The registry
  and the command host must outlive the window and its actions. During normal
  shutdown the main window is released before the command registry is shut down
  and released.
- Command handlers capture their real dependencies explicitly (the
  `Application` host in the current commands, or an exact application-service
  reference in future handlers). They do not look dependencies up globally.
  Command handlers forward service `Result` values without translating codes;
  services do not know commands exist.
- The registry is used on the application/GUI thread only. It has no internal
  locks by design, which also allows a handler to invoke or shut down the same
  registry reentrantly without deadlocking.

## 3. Command identifiers

`keymist::commands::CommandId` is a strongly typed, immutable identifier:

- It has no default constructor and no implicit conversion to or from a string.
  Every `CommandId` value is valid.
- Construct one only with `CommandId::parse(std::string_view)`, which returns
  `Result<CommandId>`.
- Identifiers are lowercase dot-separated segments such as
  `application.settings.open` or `timeline.track_1.clip-add`.
- Each segment starts with a lowercase ASCII letter and may continue with
  lowercase letters, digits, `_`, or `-`.
- Empty segments, leading/trailing dots, uppercase letters, spaces, and other
  punctuation are rejected. The maximum length is 128 UTF-8 bytes
  (`kMaxCommandIdLength`).
- Invalid input returns `ErrorCode::InvalidArgument` in the `Command` category
  with module `commands` and a detail string.
- `CommandId` supports equality, ordering (`<=>`), and `std::hash`.

Identifiers are the stable programmatic keys used for registration, lookup,
shortcuts, and future settings persistence. They are not UUIDs and are never
translated for display; the visible label lives in metadata. Built-in
application IDs are returned by immutable accessor functions
(`openSettingsCommandId()`, `exitCommandId()`) rather than by a global registry.

## 4. Command metadata and definition

`CommandMetadata` describes a command without containing behavior:

| Field | Meaning |
| --- | --- |
| `id` | Validated `CommandId`; the registry key. |
| `name` | Non-empty user-facing label. |
| `description` | Non-empty tooltip/status description. |
| `category` | `CommandCategory` used for grouping; currently only `Application`. |
| `icon` | Optional resource/path string interpreted by a UI adapter; the command domain never loads it. |
| `defaultShortcut` | Optional valid structured `Shortcut`. |
| `shortcutScope` | `Application`, `Context`, or `Panel`; defaults to `Application`. |
| `requiredContext` | Active context roots required before execution; defaults to none. |
| `checkable` | Whether availability may report a meaningful checked state. |

`CommandDefinition` combines metadata with an optional availability provider
and a required handler:

```cpp
using CommandAvailabilityProvider =
    std::function<CommandAvailability(const CommandContext &)>;
using CommandHandler = std::function<core::errors::Result<void>()>;
```

A definition with an empty name or description, an unknown category or
shortcut scope, a missing handler, or an invalid default shortcut is rejected
with `ErrorCode::InvalidArgument` in the `Command` category. Duplicate IDs are
rejected with `ErrorCode::CommandAlreadyRegistered` without replacing the
original handler or metadata. Same-scope default shortcut conflicts are rejected
with `ErrorCode::CommandShortcutConflict`. Every rejected registration leaves
the registry unchanged.

## 5. Registry API and ordering

`CommandRegistry` is a non-copyable, non-movable owner of registrations and
shortcut overrides.

| Method | Behavior |
| --- | --- |
| `registerCommand(CommandDefinition)` | Validates and atomically registers a command and its optional default shortcut. |
| `contains(id)` | Returns true only for a registered command while the registry is open. |
| `metadata(id)` | Returns a copy of metadata, or `CommandNotFound` / `CommandRegistryClosed`. |
| `commandIds()` | Returns registered IDs in deterministic lexical order (`std::map` order). |
| `availability(id, context)` | Evaluates context requirements and the availability provider without executing the handler. |
| `execute(id, context)` | Validates registry state, command existence, context, and availability, then invokes the handler. |
| `shortcutFor(id)` | Returns the effective shortcut after overrides, or `nullopt` when unbound/unregistered/closed. |
| `findShortcut(shortcut, activeScope)` | Resolves the winning command for a chord at an active scope. |
| `setShortcutOverride(id, optional<Shortcut>)` | Sets a validated override, or explicitly unbinds with `nullopt`; rejects conflicts atomically. |
| `resetShortcutOverride(id)` | Removes an override and restores the default, rejecting if the restored default would conflict. |
| `resetAllShortcutOverrides()` | Removes every override; defaults were validated at registration. |
| `shutdown()` | Closes the registry, clears registrations and overrides, and is idempotent. |

Registrations and overrides are stored by value in deterministic ordered maps.
There is no observer/event framework or second shortcut table; UI adapters read
the registry when they need current state.

## 6. Execution lifecycle and reentrancy

`execute()` validates in this order:

1. The registry is open (`CommandRegistryClosed` otherwise).
2. The command exists (`CommandNotFound` otherwise).
3. The call-site context satisfies the command's `requiredContext`
   (`CommandInvalidContext` otherwise).
4. The context requirement and availability provider indicate availability
   (`CommandUnavailable` otherwise). Provider exceptions become
   `InternalFailure` errors.
5. The handler runs.

A failure at any earlier step leaves the handler untouched and returns a
structured `Error`. Expected handler failures are returned as `Result<void>`;
their original code, category, message, detail, module, and location are
preserved and a `while executing command '<id>'` context is appended.
Exceptions thrown by a handler are caught at the registry boundary, converted
with `fromException(...)`, tagged with module `commands`, and returned as
`InternalFailure`; they are never reported as success.

Execution keeps its own `shared_ptr` to the registered entry. Consequently:

- Repeated sequential executions are supported.
- A handler may invoke another command (nested execution) on the same registry.
- A handler may invoke itself or an outer command (reentrant execution).
- A handler may call `shutdown()`. The in-flight command keeps its own entry
  alive, finishes, and reports its own result; subsequent calls observe a closed
  registry and return `CommandRegistryClosed`.
- After shutdown, `contains()` is false, `commandIds()` is empty,
  `shortcutFor()` is empty, and registration, lookup, execution, and override
  changes fail with `CommandRegistryClosed` (except `resetAllShortcutOverrides()`
  and `shutdown()`, which remain safe no-ops).

## 7. Errors

The command system reuses the centralized error system in `keymist_core`. It
adds `ErrorCategory::Command` and codes in the reserved `400-499` block:

| Code | Value | Default category | Default severity | When |
| --- | ---: | --- | --- | --- |
| `CommandNotFound` | 400 | `Command` | `Recoverable` | Lookup/execute/override for an unregistered ID. |
| `CommandAlreadyRegistered` | 401 | `Command` | `Recoverable` | Duplicate ID registration. |
| `CommandInvalidContext` | 402 | `Command` | `Recoverable` | Call-site context does not satisfy the required context. |
| `CommandUnavailable` | 403 | `Command` | `Recoverable` | Provider says the command cannot run now; detail carries the reason. |
| `CommandShortcutConflict` | 404 | `Command` | `Recoverable` | Same-scope chord conflict on register/override/reset. |
| `CommandRegistryClosed` | 405 | `Command` | `Recoverable` | Operation attempted after shutdown. |

Malformed identifiers, malformed shortcut text, invalid override values, and
invalid definitions use `ErrorCode::InvalidArgument` with category `Command`.
Unexpected exceptions use `InternalFailure` / `Internal` / `Internal`. Command
errors are created with module `commands`; expected failures are not logged
while propagating. The UI adapter reports a failed execution once at the user
interaction boundary using the existing `report()` helper.

## 8. Contexts

`CommandContext` is a small value describing which existing model/application
roots are active at a call site. It owns no model pointers and copies no state.
`CommandContextKind` currently contains only `Application = 1 << 0`, because
that is the only real application root exposed to commands today. Project,
Media, and Timeline contexts are deliberately not declared as speculative
placeholders; they are added when those models become active in the
application.

- `CommandContext::none()` has no active roots.
- `CommandContext::application()` activates the application root.
- `contains(kind)` checks one root.
- `satisfies(required)` checks that every required root is active.

The application supplies `CommandContext::application()` to the main window and
its `CommandAction`s. A command requiring a context not present at the call
site reports unavailable from `availability()` (with a reason) and fails with
`CommandInvalidContext` from `execute()` before its handler runs.

## 9. Availability and check state

`CommandAvailability` contains:

- `isAvailable`: whether the command may execute now;
- `checked`: check state for a `checkable` command;
- `reason`: optional technical explanation for logs/tooltips.

The optional availability provider is called with the active context and must
not mutate application state. If it is omitted, a command with a satisfied
context is available. The registry normalizes results:

- An inactive required context short-circuits to unavailable without calling
  the provider.
- If `isAvailable` is false, `checked` is forced to false and an empty reason is
  replaced with a generic explanation.
- If metadata is not `checkable`, `checked` is forced to false.
- Provider exceptions become `InternalFailure` errors, not unavailable states.

`availability()` returns `Result<CommandAvailability>`: an operational error
(unknown command, closed registry, provider exception) is an error, while a
valid "not currently available" evaluation is a successful result with
`isAvailable == false`. `execute()` repeats the context/availability checks so
direct callers cannot bypass the UI's disabled state.

## 10. Shortcuts

Shortcuts are structured, platform-independent values:

```cpp
struct Shortcut
{
    Key key = Key::Unknown;             // invalid default
    KeyModifier modifiers = KeyModifier::None;
};
```

`Key` covers letters, digits, punctuation, navigation/editing keys, and
function keys used by real commands; `KeyModifier` is a bitmask of `Control`,
`Shift`, `Alt`, and `Meta` (physical modifiers; `Meta` is Command on macOS and
Windows/Super elsewhere). The set grows only when a real command needs another
key.

### Defaults and platform resolution

`StandardShortcut` provides `Preferences` and `Quit` defaults. `standardShortcut`
resolves the primary modifier from a `Platform`: `Control` on Windows and Linux,
`Meta` on macOS. `hostPlatform()` is the compile-time current-platform choice
for application registration; tests resolve explicit platforms deterministically.

### Scopes and conflict policy

`ShortcutScope` distinguishes `Application`, `Context`, and `Panel` in
narrowing order. Current commands use `Application`; the narrower values keep
conflict and resolution rules ready for real context/panel commands without
adding placeholder commands.

- A shortcut chord may be assigned at most once per scope. Registering or
  overriding a command with a chord already assigned to another command at the
  same scope fails with `CommandShortcutConflict`.
- Different scopes may intentionally bind the same chord.
- `findShortcut(shortcut, activeScope)` considers bindings at `activeScope` and
  broader scopes (rank `<= activeScope`) and returns the narrowest matching
  binding, so Panel beats Context and Context beats Application. A binding at a
  narrower scope is not returned when a broader scope is the active one.
- Because same-scope chords are unique by construction, resolution is
  deterministic without ordering rules.

### Overrides, reset, and future persistence

`setShortcutOverride(id, shortcut)` applies a user-style override, checking it
against all other effective bindings at the command's scope; `std::nullopt`
explicitly unbinds the command. `resetShortcutOverride(id)` restores the
default, failing atomically if that default would conflict with another
effective override. `resetAllShortcutOverrides()` restores every default, which
cannot conflict because defaults were validated at registration. Failed changes
leave previous bindings untouched. There is no shortcut customization UI yet.

For future persistence through the existing application settings system,
`formatShortcut(shortcut)` produces deterministic canonical text (modifiers in
`Ctrl`, `Alt`, `Shift`, `Meta` order, for example `Ctrl+Shift+F5`) and
`parseShortcut(text)` validates it (case-insensitive tokens, documented
aliases, rejection of duplicates, unknown tokens, and empty/multi-key input).
The intended boundary is that `ConfigurationService` stores these strings in
`keymist.ini` and reapplies them through the registry override APIs; the command
domain never includes Qt or `QSettings`. Persistence wiring itself is not yet
implemented.

## 11. Qt integration

`keymist::ui::CommandAction` is a `QAction` subclass and an adapter only:

- Construction takes the registry, command ID, active context, and optional Qt
  parent. It connects `QAction::triggered` to the registry dispatch slot and
  refreshes from the registry.
- `refresh()` reads metadata, effective shortcut, and availability/check state
  from the registry. It sets text, tooltip/status tip, optional icon path string,
  checkability, shortcut and shortcut context, enabled state, and checked state.
  Unavailable commands show their reason appended to the tooltip and in the
  status tip.
- Core shortcut modifiers are physical keys and are translated to Qt platform
  conventions: on macOS core `Meta` (the Command key) maps to
  `Qt::ControlModifier`, which Qt renders as Command, and core `Control` maps to
  `Qt::MetaModifier`; on other platforms the names map directly. Core keys map
  to `Qt::Key`. `Application`, `Context`, and `Panel` scopes map to
  `Qt::ApplicationShortcut`, `Qt::WidgetWithChildrenShortcut`, and
  `Qt::WidgetShortcut`.
- `setContext()` updates the active context and refreshes. `refresh()` is a slot
  so callers can refresh only the action(s) for a command whose state changed.
- Trigger dispatch calls `CommandRegistry::execute()`. Failures are reported once
  through the existing core error reporter and are never converted to success.
  After execution, the action refreshes if it still exists; a `QPointer` guard
  protects against destruction when a handler closes its window. The action is
  disabled and its shortcut cleared if the registry or command no longer
  exists, including after registry shutdown.

`MainWindow` composes the File menu from the registry:

```cpp
MainWindow window(registry, CommandContext::application());
window.addFileCommand(app::commands::openSettingsCommandId());
window.addFileSeparator();
window.addFileCommand(app::commands::exitCommandId());
```

The window owns created actions through Qt parenting and exposes
`refreshCommand(id)` to refresh only actions for that ID. It has no settings
signal and no command behavior of its own. The UI layer does not create a second
shortcut system or a second state source.

## 12. Application integration and lifecycle

`Application` registers commands during the startup step after configuration
is initialized and before the main window is created:

1. runtime environment
2. logging
3. configuration
4. application services
5. **commands**: create the registry and call
   `registerApplicationCommands(*commandRegistry_, *this)`
6. main window: create `MainWindow` with the registry and application context,
   add `openSettingsCommandId()` and `exitCommandId()` to the File menu, then
   restore geometry
7. shutdown handlers, ready/running, show window, event loop

The registered handlers call the real existing operations through
`ApplicationCommandHost`:

- `isSettingsAvailable()` / `openSettings()` use the existing
  `ConfigurationService` and `SettingsDialog`. The dialog receives the service
  only through the Qt-free `ApplicationSettingsGateway` contract from
  `keymist_application`; it never sees `QSettings` or includes
  `configuration/ConfigurationService.h`. The settings command reports
  unavailable when configuration is absent and its host method returns
  `ResourceUnavailable` if the window or configuration is missing.
- `exitApplication()` calls `MainWindow::close()` and returns
  `OperationCancelled` if the window rejects the close request. It does not call
  `QApplication::exit()` directly or bypass the normal close/last-window-closed
  shutdown path.

Shutdown runs cleanup in reverse order: the main window is released first, then
the command registry is shut down and released, then application services stop
their probe workers and are released, then configuration is saved and released,
then logging shuts down. The registry must not outlive the window's actions, and
the application host must outlive command execution.

## 13. Undo/Redo boundary

Reversible clip editing and undo/redo now exist in `keymist_project::edit` and
`keymist_application` (`EditOperations`, `UndoHistory`), but the command system
does not implement or claim undo. Commands are user-action dispatch and
validation metadata, not undoable transactions and not an undo history. They do
not record reversible edits, coalesce changes, or own document state. No
timeline edit commands are registered yet.

When timeline edit commands are added, their handlers call
`application::EditOperations` and record successful operations in
`UndoHistory` using explicit references wired at composition time. Undo/redo
commands call `UndoHistory`; they do not re-run the original edit command and
do not bypass validation. See
[Module interfaces](MODULE_INTERFACES.md) and
[ADR 0002](../decisions/0002-timeline-edit-command-undo-boundaries.md). Undo/redo
must not be faked by wrapping simple state assignments or by adding commands for
nonexistent editing behavior.

## 14. Adding a command

Only add a command when the operation it invokes actually exists and is
user-invokable.

1. Choose a stable lowercase dot-separated ID and add an immutable accessor for
   built-in IDs if needed; never renumber or reuse IDs for different behavior.
2. Define `CommandMetadata` with non-empty name/description, a real category,
   required context (only real application model roots), checkable flag only if
   state is meaningful, and a valid default shortcut only if appropriate.
3. Implement the handler against the real owning operation. Capture explicit
   dependencies; return `Result<void>` for expected failures; do not throw for
   normal failures and do not log while propagating.
4. Provide an availability provider only if availability is dynamic; it must be
   side-effect-free and reflect the real operation's state.
5. Register the command in the appropriate application/library registration
   function and check the returned `Result`. Ensure duplicate IDs and
   same-scope shortcut chords are handled as errors.
6. Add tests for registration, metadata, context/availability rejection,
   handler behavior, errors, shortcuts, and any reentrancy or ownership edges.
7. Expose it in the UI through `CommandAction`/`MainWindow` only if it belongs
   in a real menu or toolbar; the UI must not duplicate its behavior.
8. Update this document and the relevant lifecycle/settings documentation.

## 15. When direct calls remain preferable

Use the command system for discrete user-invokable actions that need stable
identity, metadata, availability/check state, shortcuts, or a UI action adapter.
Do not route ordinary programmatic work through commands:

- Domain/model APIs, validation, project/media/timeline operations, and
  serialization remain direct typed calls.
- Startup/shutdown, cleanup, logging, configuration loading/saving, and tests
  call the owning service directly.
- Internal batch operations, background work, and operations without a user
  trigger or UI presence should not be wrapped in a command just to have one.
- Preferences and settings workflows stay in `SettingsDraft` /
  `ApplicationSettingsGateway` / `ConfigurationService`; there is no command for
  every settings field.
- Do not create a command as a service locator or as a way to avoid passing
  explicit dependencies.

The command registry composes with existing APIs; it does not replace them.

## 16. Tests

`keymist_commands_tests` in `tests/commands/` covers identifiers, shortcut
formatting/parsing/platform defaults, deterministic registration/order, invalid
definitions, duplicate IDs, shortcut conflicts and scope resolution, overrides
and resets, repeated/nested/reentrant execution, shutdown during execution,
context and availability rejection, check-state normalization, expected errors,
and exception containment.

`keymist_app_tests` includes `tests/app/commands/application_commands_test.cpp`,
which exercises the real registered application commands against a fake
`ApplicationCommandHost` (metadata, platform defaults, settings availability,
host failures/exceptions, invalid contexts, duplicate registration, and
shortcut resolution) without requiring Qt.

`tests/app/commands/command_action_test.cpp` is the Qt adapter suite. It is
built as `keymist_ui_tests` only when `keymist_ui`/Qt Widgets is available and
runs headlessly with `QT_QPA_PLATFORM=offscreen`; it verifies metadata/check
state/availability/shortcut mapping, dispatch and refresh, error reporting,
shutdown during execution, and targeted `MainWindow` refresh.
