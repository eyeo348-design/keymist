# Module interfaces

This document inventories the module boundaries and public contracts that exist
in Keymist today, and lists deferred contracts that are intentionally not
implemented yet. It complements [Module dependencies](MODULE_DEPENDENCIES.md)
and [Module communication](MODULE_COMMUNICATION.md).

**Status legend**

- **Current** — implemented in the repository and tested where noted.
- **Proposed (deferred)** — a documented future boundary only; no header,
  target, or behavior exists yet.

The guiding rule is to prefer a concrete public class or free function unless a
real substitution, isolation, or testing need justifies a pure virtual
interface. The current pure interfaces are limited to `ProbeBackend`,
`ApplicationSettingsGateway`, and `ApplicationCommandHost`, each of which
isolates a replaceable external dependency or host callback.

## 1. Module boundary model (current)

| Module / target | Primary responsibility | Owns | Exposes | Must not know about | May depend on | Internal details |
| --- | --- | --- | --- | --- | --- | --- |
| `keymist_core` | Application-independent foundations | Error/result vocabulary, logger, exact IDs, time/timebase, frame rate, sequence/video value types, UUID generation | Public headers under `keymist/core/` | Project, media files, commands, UI, Qt, settings persistence, JSON | C++ standard library, platform/thread support only | Error/model helpers, log formatter, secure RNG platform files, video error mapping |
| `keymist_commands` | Application-level command registry and shortcut system | Command IDs, metadata, contexts, availability providers, handlers, registry, structured shortcuts | `CommandRegistry`, `CommandDefinition`, `CommandId`, `CommandMetadata`, `CommandContext`, `Shortcut` | Project/timeline mutation rules, widgets, `QAction`, application services, Qt | `keymist_core` | Registry entry storage, shortcut resolution tables, parsing helpers |
| `keymist_media` | Media identity, metadata, catalog, and metadata probing | `MediaSource`, `MediaCatalog`, metadata/stream/format value types, `ProbeBackend` contract, `ProbeService`, probe cache, result types | Public headers under `keymist/media/` | Project/sequence/timeline, UI, decoding/rendering, application, project file format | `keymist_core` | Probe JSON normalizer, ffprobe backend process runner, cache internals, worker pool implementation |
| `keymist_project` | In-memory project domain model and domain edit rules | `ProjectDocument`, `ProjectMetadata`, `ProjectSettings`, `MediaLibrary`/`MediaBin`/`MediaAsset`, `Sequence`/`Track`/`Clip`/`Marker`, validation, `project::edit` operations | Public headers under `keymist/project/` and `keymist/project/edit/` | JSON/filesystem, Qt, media decoding/probing implementation, UI, application services | `keymist_core`, `keymist_media` | Validation traversal, error construction, track/clip editing helpers, `replaceClip` internals |
| `keymist_project_io` | Project-file format and filesystem persistence | Deterministic JSON serializer, strict reader, schema/version checks, resource limits, atomic save, transactional load, path resolution | `serializeProject`, `deserializeProject`, `saveProject`, `loadProject`, `resolveMediaPath`, `ProjectLoadResult` | Media decoding/probing, UI, application session state, clock updates, schema migration (not yet implemented) | `keymist_core`, `keymist_media`, `keymist_project` | `JsonValue`, `ProjectSchema`, reader/writer helpers, temporary-file naming |
| `keymist_application` | Application use cases and coordination | Active `ProjectSession`, import coordination, sequence coordination, timeline edit commands (`EditOperations`), undo/redo history (`UndoHistory`), explicit `ApplicationServices` composition, settings gateway contract and `SettingsDraft` | Public headers under `keymist/application/` | UI/widgets, Qt, `QSettings`, JSON format, media process execution, FFmpeg, command registry | `keymist_core`, `keymist_media`, `keymist_project`, `keymist_project_io` | Candidate copy/publish helpers, two-phase import preparation, error helpers, undo entry storage |
| `keymist_lifecycle` | Qt-independent application state machine and application commands | `ApplicationState`, `ApplicationLifecycle`, exit codes, application metadata, `ApplicationCommandHost`, application command IDs/registration | Headers under `src/app/application/` (included by tests and `keymist`) | Qt widgets, project/media internals, settings storage details, timeline editing | `keymist_core`, `keymist_commands` | Lifecycle transition implementation, cleanup stack |
| `keymist_configuration` | Qt Core settings persistence adapter | `ConfigurationService` implementing `ApplicationSettingsGateway` over `QSettings`; compatibility alias header | `ConfigurationService`, `SettingsDraft` alias (public headers contain no Qt types) | UI, project/timeline, media, commands, lifecycle | `keymist_application`, `keymist_core`; `Qt6::Core` privately | INI keys, validation, migration, recent-project storage, all `QSettings` usage |
| `keymist_ui` | Qt Widgets presentation | `MainWindow`, `SettingsDialog`, `CommandAction`, future panels/dialogs/item models | Headers under `keymist/ui/` (public Qt Widgets types) | Domain mutation, `QSettings`, persistence, media decoding/rendering, command execution rules | `keymist_commands`, `keymist_application` (Qt-free contracts), `keymist_core`, `Qt6::Widgets` | Widget layout, dialog interaction, action binding, display formatting |
| `keymist` executable | Composition root and process entry | `QApplication`, `Application`, paths, Qt log adapter, one `ApplicationServices`, one configuration service, one command registry, main window | No public library API | Domain rules duplicated from lower modules | All modules plus `Qt6::Widgets` | Startup wiring, shutdown order, geometry conversion |
| Reserved: timeline/audio/effects (`src/*/.gitkeep`) | Future feature boundaries | Nothing yet | Nothing yet | They must not re-create project/timeline data or require UI | See [Module dependencies](MODULE_DEPENDENCIES.md#3-allowed-and-forbidden-dependencies) | — |

The existing `src/timeline` directory is still reserved. Clip editing and
undo/redo were placed in `keymist_project::edit` (domain rules and parameters)
and `keymist_application` (session-bound execution and history) because the
timeline data model itself is owned by `keymist_project`. This avoids a second
timeline model or empty target.

## 2. Current interface inventory

Notation: **value** ownership means callers own copies/moves; **borrowed**
means a non-owning reference that must outlive the user; **sync** means the
call completes before returning. “No” in cancellation/progress means the
current contract has no asynchronous phase to cancel or report on.

### Core

| Property | `Result<T[, E]>`, `Error`, `ErrorCode` | Logging (`Logger`, `LogRecord`, handlers) | Core value/time contracts (`Ids`, `TimeValue`, `TimeRange`, `Timebase`, `SequenceConfig`, ...) |
| --- | --- | --- | --- |
| Owning module | `keymist_core` | `keymist_core` | `keymist_core` |
| Purpose | Single error/result vocabulary across all modules | Thread-safe diagnostic logging without coupling to Qt | Shared identities, exact rational time, video/sequence configuration |
| Consumers | Every module | All modules and adapters | All modules |
| Implementation | Header templates + `Error.cpp` | `Logger` concrete singleton-style service with configured handlers; Qt handler adapter in `src/app/logging` | Concrete value classes/factories |
| Dependencies | Standard library | Standard library, `Threads::Threads` | Standard library |
| Ownership | Value | Global logger instance is process-owned; records/handlers are values/callables | Value |
| Lifetime | Value; context chains copy into `Error` | Logger configured during startup and shut down at process exit | Value |
| Threading | Values safe to copy/read; no shared mutation | Logger is thread-safe by contract | Immutable values; safe to read concurrently |
| Errors | The contract itself | Logging never replaces error returns; invalid config reports via return values | Factories return `Result<T>` |
| Cancellation / Progress | No / No | No / No | No / No |
| Completion | Synchronous return | Synchronous call; sinks flush per logger policy | Synchronous factory/accessor |
| Testing | `tests/core/errors` | `tests/core/logging` | `tests/core` suites |
| Necessity | Avoids competing result/error frameworks; concrete value types are sufficient | Concrete; Qt isolation achieved by handler adapter, not an abstract logger | Concrete value types; no virtual dispatch on hot data paths |

### Commands

| Property | `CommandRegistry` / `CommandDefinition` | Command metadata, IDs, contexts, shortcuts (`CommandId`, `CommandMetadata`, `CommandContext`, `Shortcut`) |
| --- | --- | --- |
| Owning module | `keymist_commands` | `keymist_commands` |
| Purpose | Register commands with availability and handler; validate context/availability and execute on the owning thread | Stable command identity, descriptions, shortcut chords/scopes, and context requirements |
| Consumers | `keymist_lifecycle`, `keymist_ui`, tests | `CommandRegistry`, `keymist_ui::CommandAction`, lifecycle command registration |
| Implementation | Concrete `CommandRegistry`; handlers are `std::function<Result<void>()>`; availability provider is a `std::function` | Concrete value types with parse/format helpers |
| Dependencies | `keymist_core` (`Result`, `Error`) | `keymist_core` |
| Ownership | Registry owns definitions/handlers by value; callers own registry (one per application, created by composition root) | Value |
| Lifetime | Registry must outlive UI actions and command execution; `shutdown()` closes it and in-flight commands finish | Value |
| Threading | Single-threaded on owning/UI thread; supports reentrant/nested execution; no locks | Value; safe to read |
| Errors | `Result<void>` / `Result<CommandMetadata>` with command-specific `ErrorCode`s; handler exceptions become `InternalFailure` | Parsing returns `Result` |
| Cancellation / Progress | No / No | No / No |
| Completion | Synchronous return after handler finishes | Synchronous |
| Testing | `tests/commands`, `tests/application/command_integration_test.cpp`, `tests/app/commands` | `tests/commands` |
| Necessity | Concrete registry is sufficient; no alternate implementation exists. Commands deliberately have no project mutation rules | Value types |

### Media

| Property | Media model (`MediaSource`, `MediaCatalog`, metadata streams/formats) | `ProbeBackend` | `ProbeService` / `ProbeTask` |
| --- | --- | --- | --- |
| Owning module | `keymist_media` | `keymist_media` | `keymist_media` |
| Purpose | Stable source identity, availability, technical metadata, catalog lookup/validation | Isolate a concrete inspection tool (currently external `ffprobe`) from service policy | Bounded worker pool, timeouts, cache, batching, progress, cancellation, task handles |
| Consumers | `keymist_project`, `keymist_project_io`, `keymist_application`, tests | `ProbeService` only | `keymist_application::MediaImportService`, `ApplicationServices` |
| Implementation | Concrete domain values | Pure virtual interface; `FfprobeBackend` production adapter; `FakeProbeBackend` in tests | Concrete final class |
| Dependencies | `keymist_core` | `keymist_core` (`Result`, `Error`), filesystem/chrono/string | Backend + `keymist_core` (`Result`) |
| Ownership | Value (`MediaCatalog` owns `MediaSource` values) | `ProbeService` owns backend via `std::unique_ptr`; caller of `ProbeService` owns service | Caller owns service; async tasks returned as `shared_ptr<ProbeTask>` and may outlive service |
| Lifetime | Value; project copies/moves catalog consistently | Outlives service's use; destroyed with service | Service destructor cancels and joins workers; task handle stays valid and returns terminated result after service death |
| Threading | Values are single-owner/immutable-read; catalog mutation on owning thread | Synchronous, called concurrently from multiple probe workers; implementation must be thread-safe | Service APIs thread-safe for submit/cancel/wait; backend runs on workers; progress/completion callbacks run on worker threads |
| Errors | Factories/validation return `Result`; invalid metadata rejected | `Result<ProbeBackendResponse, ProbeFailure>` | Per-file `ProbeFailure` + batch-level failure; service errors where submission/limits fail |
| Cancellation | No / No | Receives `ProbeCancellationToken`; must observe promptly | `ProbeTask::cancel()` / token; cancelled batch returns `cancelled = true` and releases resources |
| Progress | No | No | `ProbeProgressCallback` on worker thread; optional per-service/batch progress |
| Completion | Synchronous factory/accessor | Synchronous return | `ProbeCompletionCallback` on worker thread or `ProbeTask::wait()` |
| Testing | `tests/media` | Fake backend provides isolation for service tests | `tests/media/probe` with fake backend |
| Necessity | Concrete values; no backend abstraction needed | Pure interface justified: production tool can be replaced and faked; keeps process/FFmpeg details out of service policy | Concrete class; concrete `ProbeTask` handle |

### Project domain and edit operations

| Property | Project model (`ProjectDocument`, `Sequence`, `Track`, `Clip`, `MediaLibrary`, `validateProject`) | `project::edit` (`addClip`, `removeClip`, `moveClip`, `trimClip`, `EditOperation`) |
| --- | --- | --- |
| Owning module | `keymist_project` | `keymist_project` (`keymist/project/edit/EditOperations.h`) |
| Purpose | Authoritative in-memory representation of project/timeline state and whole-document validation; enforces clip/track/time invariants | The single approved domain mutation path for basic clip edits; validates and executes exactly once, returning forward/inverse parameters |
| Consumers | `keymist_project_io`, `keymist_application`, tests | `keymist_application::EditOperations` |
| Implementation | Concrete value classes and `validateProject()` | Concrete free functions over `ProjectDocument&`; `EditOperation` variant holds `AddClipData`, `RemoveClipData`, `MoveClipData`, `TrimClipData` |
| Dependencies | `keymist_core` (IDs/time/types), `keymist_media` (`MediaSourceId`) | `keymist_project` model headers, `keymist_core` |
| Ownership | Value; caller owns document and copies for transactional candidates | Caller owns document; data structs and returned operation are values; no retained references |
| Lifetime | Value; copying produces independent document | Single call only; references passed in must remain valid for the call |
| Threading | Single-owner/non-thread-safe; mutation only on owning thread | Same as document; must run on document's owning thread |
| Errors | Constructors/mutators return `Result`; `validateProject` returns `ValidationReport` | `Result<EditOperation>`; invalid/unknown sequence, track, clip, clip type, media, range, or markers return `InvalidArgument` (domain error module `project`) |
| Cancellation / Progress | No / No | No / No |
| Completion | Synchronous | Synchronous; operation returned after mutation and before publication |
| Testing | `tests/project` model/validation suites | `tests/project/edit_operations_test.cpp` (forward/inverse, identity preservation, invalid requests) |
| Necessity | Concrete domain model is the single source of timeline rules | Free functions + value commands are sufficient; no virtual interface until alternate backends exist. Avoids duplicating move/trim/split/delete rules in history, commands, or UI; redo/undo replay through the same functions |

`EditOperation` carries both directions:

- `AddClip` — `AddClipData` carries optional `clipId` (filled with the generated
  identity before returning), full clip state (including markers and enabled),
  and its inverse `RemoveClipData` captures the complete clip state.
- `RemoveClip` — `RemoveClipData` forward and `AddClipData` inverse with the
  original `clipId` and complete state, so undo restores the exact clip.
- `MoveClip` — `MoveClipData {sequenceId, clipId, from, to}`; inverse swaps
  `from`/`to`.
- `TrimClip` — `TrimClipData {sequenceId, clipId, from, to}`; inverse swaps
  `from`/`to`.

`Track::replaceClip()` preserves vector position when changing a clip's time
values; `Sequence::tracks()` provides non-const track access for domain
operations. These are supporting domain APIs, not a second edit path.

### Project persistence

| Property | `project_io` free functions (`serializeProject`, `deserializeProject`, `saveProject`, `loadProject`, `resolveMediaPath`) |
| --- | --- |
| Owning module | `keymist_project_io` |
| Purpose | Deterministic JSON format, strict bounded parsing, version checks, atomic save, transactional load, path resolution |
| Consumers | `keymist_application::ProjectSession`, tests |
| Implementation | Concrete free functions; internal JSON/schema reader/writer |
| Dependencies | `keymist_core`, `keymist_media`, `keymist_project` |
| Ownership | Value inputs; loaded result owns document + validation report |
| Lifetime | Call-scoped; no retained state or filesystem handles |
| Threading | Caller-thread synchronous; file I/O may block, so callers choose an appropriate thread (never inside a real-time/UI-sensitive path without need) |
| Errors | `Result<std::string>`, `Result<ProjectLoadResult>`, `Result<void>`; stable project/file error codes |
| Cancellation / Progress | No / No |
| Completion | Synchronous |
| Testing | `tests/project_io` round-trip/corruption/version/path suites |
| Necessity | Free functions + values avoid introducing an I/O object lifetime; format stays behind a small boundary with no domain leaks |

### Application layer

| Property | `ProjectSession` | `MediaImportService` | `TimelineService` |
| --- | --- | --- | --- |
| Owning module | `keymist_application` | `keymist_application` | `keymist_application` |
| Purpose | Own active document, file path, dirty state, validation report, clock; transactional `replaceProject()`; create/open/save/save-as/close | Two-phase media import: prepare/probe off-thread, commit on owning thread | Add/remove sequence workflows over the domain model |
| Consumers | All application services, `keymist` composition root, tests | `ApplicationServices`, future UI/import command handlers | `ApplicationServices`, future timeline command handlers |
| Implementation | Concrete final class; owns `std::optional<ProjectDocument>` | Concrete final class; borrows session + `ProbeService` | Concrete final class; borrows session |
| Dependencies | `keymist_project`, `keymist_project_io`, `keymist_core` | `ProjectSession`, `ProbeService`, `keymist_media`, `keymist_project` | `ProjectSession`, `keymist_project` |
| Ownership | Owns document/path/report; callers own session | Borrows both dependencies; owns no project or worker state | Borrows session |
| Lifetime | Outlives all services that borrow it; no callbacks retain project pointers | Outlives only while session/probe service live; `PreparedMediaImport` captures `ProjectId` so stale plans are rejected | Session outlives service |
| Threading | Single-owner, owning/UI thread | `prepareImport` sync on caller; `prepareImportAsync` probes on worker and delivers callback on worker; `commitImport` and `importMedia` on owning thread | Owning thread only |
| Errors | `Result<...>`; `OperationCancelled` when unsaved-project protection rejects; validation errors from `replaceProject` | `Result<PreparedMediaImport>` / `Result<ImportedMedia>`; structured probe failures preserved; stale plan rejected | `Result`; domain validation propagated |
| Cancellation | No (synchronous lifecycle ops) | Async prepare returns `shared_ptr<ProbeTask>` which can be cancelled; commit not cancellable | No |
| Progress | No | Delegated to probe service options/handlers; completion callback or wait on task | No |
| Completion | Synchronous | Async completion callback (worker thread) or task wait; commit synchronous | Synchronous |
| Testing | `tests/application/project_session_test.cpp` | `tests/application/media_import_service_test.cpp` with fake backend | `tests/application/timeline_service_test.cpp` |
| Necessity | Concrete owner; no alternate session implementation | Concrete coordinator; abstraction not needed over existing session/probe contracts | Concrete; domain owns sequence rules |

| Property | `EditOperations` | `UndoHistory` | `ApplicationServices` |
| --- | --- | --- | --- |
| Owning module | `keymist_application` | `keymist_application` | `keymist_application` |
| Purpose | Session-bound execution of approved edits: copies active doc, calls `project::edit`, publishes via `replaceProject`; replays forward/inverse for redo/undo | Record reversible operations, truncate redo future on new edit, bounded capacity (default 50), delegate undo/redo to `EditOperations` | Explicitly own shared application services in dependency order |
| Consumers | Command handlers (future timeline commands), `UndoHistory`, tests | Command handlers (future undo/redo), tests | `keymist` executable, tests |
| Implementation | Concrete final class borrowing `ProjectSession&` | Concrete final class; stores `Entry{sequenceId, EditOperation}` values | Concrete final class owning `ProjectSession`, `ProbeService`, `MediaImportService`, `TimelineService` in that order |
| Dependencies | `ProjectSession`, `project::edit`, `keymist_core`, `keymist_project` | `project::edit` values, `keymist_core`; takes `EditOperations&` per call | All application services + `ProbeBackend` injected via `Dependencies` |
| Ownership | Non-owning session reference; never retains project/sequence/track/clip pointers between calls | Owns history entries; does not own session or `EditOperations` | Owns all listed members by value/unique_ptr |
| Lifetime | Must not outlive session | Independent of session; must be cleared/replaced by the owner when the active project closes or is replaced to avoid stale replay | Composition root owns it for application lifetime; destruction reverses dependency order |
| Threading | Session owning/UI thread only; synchronous | Same thread as `EditOperations`; no locks | Constructed and used on owning thread; background work only inside `ProbeService` |
| Errors | `Result<EditOperation>`; `ResourceUnavailable` when no project is open; domain `InvalidArgument` for unknown/invalid targets; publication errors propagated | `undo`/`redo` return `Result<void>` with `ResourceUnavailable` when nothing to undo/redo; replay errors propagate without advancing position | Construction does not fail; methods return `Result` |
| Cancellation / Progress | No / No | No / No | No / No |
| Completion | Synchronous; operation returned only after validated publication | Synchronous; history position advances only after successful replay | Synchronous accessors |
| Testing | `tests/application/edit_operations_test.cpp` | `tests/application/undo_history_test.cpp` (capacity, branch truncation, remove/restore identity, empty errors) | `tests/application/application_services_test.cpp` |
| Necessity | Concrete service; hides candidate-copy/publish invariant and gives one approved application edit path. No virtual dispatch in edit path | Concrete history; the dependency on execution is inverted at call time via `EditOperations&`, so no stored session/project dependency | Concrete composition object; explicit constructor dependencies replace a service locator |

`UndoHistory::record(sequenceId, operation)` does not execute the edit; it
records an already-completed operation. `UndoHistory::undo()` calls
`editOperations.applyInverse(entry.operation)`, and `redo()` calls
`applyForward(entry.operation)`. Both directions use the same
`EditOperations::applyData()` and `project::edit` functions; there is no second
undo mutation implementation.

### Lifecycle, settings, presentation, composition root

| Property | `ApplicationSettingsGateway` + `SettingsDraft` | `ConfigurationService` | `ApplicationLifecycle` / `ApplicationCommandHost` / `registerApplicationCommands` |
| --- | --- | --- | --- |
| Owning module | `keymist_application` contract; implementation in `keymist_configuration` | `keymist_configuration` | `keymist_lifecycle` |
| Purpose | Qt-free settings values and transactional apply contract; editable snapshot/dirty/validation workflow | Persist, validate, migrate, and store recent projects using `QSettings` | Lifecycle state machine, shutdown cleanup, and application command definitions/host callbacks |
| Consumers | `keymist_ui::SettingsDialog`, `keymist_lifecycle` commands via host, `keymist_configuration`, tests | `keymist` executable | `keymist` executable, tests |
| Implementation | Pure virtual gateway; concrete `SettingsDraft` | Concrete final class implementing gateway; compatibility alias header | Concrete lifecycle; pure virtual host implemented by `keymist::Application`; command handler closures capture host reference |
| Dependencies | `keymist_core` | Gateway contract + `QSettings` (private Qt Core) | `keymist_commands`, `keymist_core` |
| Ownership | Caller owns draft; gateway reference borrowed by dialog/draft for call duration | Executable owns service; service owns storage access | Executable owns lifecycle/host; registry owns registered handlers referencing host |
| Lifetime | Gateway outlives dialog and draft calls | Process/application lifetime; destroyed before logging/exit | Host outlives command registry entries that reference it; lifecycle owns cleanup order |
| Threading | Owning/GUI thread | Owning/GUI thread | GUI/application thread |
| Errors | `applySettings` returns `Result<void>`; validation errors reported as `Error`; draft never mutates on failed apply | `Result<void>`; read-only/migration failures mapped to stable errors | Host methods return `Result<void>`; commands receive availability state |
| Cancellation / Progress | No / No | No / No | No / No |
| Completion | Synchronous | Synchronous | Synchronous command dispatch; lifecycle shutdown runs cleanup synchronously |
| Testing | Fake gateway/draft tests in `tests/application/application_settings_test.cpp` | Headless Qt Core tests in `tests/app/configuration` | `tests/app/lifecycle`, `tests/application/command_integration_test.cpp` |
| Necessity | Pure interface justified to keep UI/application free of `QSettings` and allow a fake gateway | Concrete adapter | Pure `ApplicationCommandHost` isolates lifecycle library from concrete Qt application/UI; concrete lifecycle otherwise |

| Property | `MainWindow`, `SettingsDialog`, `CommandAction` | `keymist` executable / `Application` |
| --- | --- | --- |
| Owning module | `keymist_ui` | executable composition root (`src/app`) |
| Purpose | Present state, collect user input, adapt command registry to Qt actions; settings dialog edits `SettingsDraft` over `ApplicationSettingsGateway` | Wire lifecycle, services, configuration, command registry, UI; own process lifetime and shutdown order |
| Consumers | `keymist` executable | OS entry point |
| Implementation | Concrete Qt Widgets classes; `CommandAction` binds registry metadata/availability/shortcuts and dispatches only through registry | `main()` + `Application` concrete composition class |
| Dependencies | `Qt6::Widgets` (public), `keymist_commands`, `keymist_application` contracts | All production modules, `Qt6::Widgets` |
| Ownership | Qt parent-child/widget lifetime; borrowed gateway/registry/application contracts | Owns configuration, registry, `ApplicationServices`, main window via `unique_ptr`/Qt ownership |
| Lifetime | Parent widget or modal stack scope; never retains destroyed callbacks | Process lifetime; shutdown reverses startup order |
| Threading | GUI thread only; updates on GUI thread | GUI thread; background work delegated to probe service and marshalled back |
| Errors | Displays returned errors; does not throw across module boundaries | Logs and reports startup/shutdown failures through existing error/logging systems |
| Cancellation / Progress | No direct cancellation; future progress UI must marshal value callbacks | No app-level cancellation API; probe tasks own cancellation |
| Completion | Synchronous signal/action handlers | Startup completes synchronously then enters Qt event loop |
| Testing | `tests/app/commands/command_action_test.cpp` (Qt offscreen where configured) | Lifecycle/command composition tests cover Qt-independent parts; full executable verified by build/CI |
| Necessity | Concrete widgets/adapters; no presentation abstraction per widget | Concrete composition root; no global locator |

### Current interface necessity summary

- **Pure virtual interfaces kept:** `ProbeBackend` (external tool
  substitutability), `ApplicationSettingsGateway` (Qt storage isolation),
  `ApplicationCommandHost` (lifecycle library decoupled from concrete Qt
  application/UI). Each has a production implementation and/or a meaningful
  test fake.
- **Concrete public classes/free functions preferred:** domain values and edit
  operations, project I/O, project session, import/timeline/edit services,
  undo history, command registry, lifecycle, widgets. Adding virtual dispatch
  or pimpl layers would add cost without a current second implementation.
- **No interface added just for module communication:** module boundaries use
  concrete public APIs and value types; testing substitutes only the external
  probe backend, settings gateway, and command host.

## 3. Deferred interfaces (proposed, not implemented)

These are intentionally documented rather than implemented. Each entry states
the minimum contract direction and why it is deferred.

| Proposed contract | Owning module | Minimum direction | Why deferred |
| --- | --- | --- | --- |
| `MediaDecoder` / media source reader | `keymist_media` | Request source/stream + source-time range + target format + cancellation token; return owned frame/sample buffers or structured error; asynchronous via a task/queue boundary | FFmpeg build/linkage and licensing strategy is unresolved; no decoding code exists yet. Keep FFmpeg types private to adapters when introduced |
| Thumbnail request service | `keymist_media` (or application adapter) | Request `(MediaSourceId, source time, max dimensions)` -> bounded image buffer/result; cancellable; cache owned by service | Depends on decoder/source access; no UI consumer yet |
| `TimelineEvaluator` | future timeline/preview layer (likely `keymist_project`-dependent, not UI) | Pure value evaluation of a project snapshot + sequence + timeline time/range into active layer order and source-time mappings; shared by preview and export | Requires frame/audio format decisions and effect model; must not duplicate track/clip rules |
| `FrameRequest` / `FrameResult` + stale generation rejection | preview/playback layer | Monotonic request generation; result carries its generation/timestamp; requester discards stale results and cancels obsolete work | Depends on evaluator/decoder/frame format; no preview backend yet |
| Frame cache | preview/playback layer | Bounded memory budget, key by evaluated frame identity, explicit eviction; no ownership of project state | No preview implementation; avoid speculative allocator before workload measurements |
| Playback controller | future playback/timeline module | Own playback clock/state, schedule frame requests, coordinate video/audio, expose transport and cancellation | Depends on audio clock/video presentation policy not yet designed |
| Preview renderer / UI preview adapter | `keymist_ui` + render adapter | Consume frame results on GUI thread, present in widget; no decoding/compositing in widget | Depends on preview frame representation and Qt rendering choice |
| Audio decoder / mixer / output | future `keymist_audio` + media decoder | Bounded sample buffers, explicit sample rate/channel layout/format, lock-free or short-locked queues, audio-clock master policy, cancellation/shutdown | No audio engine yet; real-time constraints need dedicated design |
| Export pipeline / job / queue | future render/export component | Immutable project snapshot + export config + range; shared evaluator/compositor/mixer; bounded streaming to encoder/muxer; progress/cancel/completion; temp-file cleanup; encoder availability abstraction | Depends on decoder/evaluator/encoder licensing; must not reimplement timeline evaluation |
| Effects/transitions contracts | future `keymist_effects` + project schema | Minimal parameter/identity values with deterministic evaluation order and persistence; no plugin framework | No effect UI/processing need yet; avoid committing parameter schema prematurely |
| `TextRasterizer` | Core-facing contract (likely `keymist_core` or a text/render interface module), Qt adapter in UI/infrastructure | Input text + style/font metrics + layout box; output rasterized image/alpha; implementation uses Qt `QTextLayout`/`QTextDocument` for Arabic/RTL shaping; Core never includes Qt | No text clip/title rendering yet; direction agreed, contract shape depends on render output format |
| Project schema migration hook / autosave/recovery | `keymist_project_io` + application lifecycle | Versioned migration step before validation; autosave snapshots written atomically off UI thread, recovery decision on owning thread | No schema version beyond current; no autosave policy/UX designed. Do not add placeholder migration code |

No deferred contract above is referenced by current public headers or CMake
targets as if it already existed.
