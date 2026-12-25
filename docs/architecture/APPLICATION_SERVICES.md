# Application services

Keymist has a Qt-independent application services layer between the application
shell (or command handlers) and the lower-level modules. It coordinates
application-level workflows that need more than one existing module: the active
project session, project persistence, media probing and import, and the
sequence-level timeline operations that exist in the project domain today.

The layer is deliberately thin. It owns no project, media, or timeline model of
its own; those remain in `keymist_project`, `keymist_media`, and
`keymist_project_io`. It contains no Qt, JSON, filesystem format code, process
execution, or domain algorithms. Services call the existing domain and
infrastructure APIs, own the small amount of application state that has no
other owner, and return the shared `Result`/`Error` values.

This document describes the implemented design. For the surrounding module
boundaries, see [Architecture overview](overview.md) and
[Project structure](PROJECT_STRUCTURE.md). For related systems, see
[Project data model](PROJECT_DATA_MODEL.md),
[Project serialization](PROJECT_SERIALIZATION.md),
[Media probing](MEDIA_PROBING.md),
[Application lifecycle](APPLICATION_LIFECYCLE.md),
[Command system](COMMAND_SYSTEM.md), and
[Error handling](ERROR_HANDLING.md).

## 1. Scope and integration flow

The intended direction of calls is:

```text
UI -> Command System -> Application Services -> Domain / Infrastructure
```

- The UI layer displays state and turns user gestures into command execution or
  direct service calls. It does not save projects, probe media, or edit project
  values itself.
- Command handlers remain commands: identifiers, metadata, availability, and
  execution validation stay in `keymist_commands`. A handler that performs a
  service operation captures the relevant service by reference explicitly and
  forwards its `Result` unchanged.
- Application services coordinate existing operations and own application state
  that spans modules: one active project, its optional file path, its dirty bit,
  the latest validation report, probe service ownership, media import planning,
  and sequence-level timeline coordination.
- Domain and infrastructure modules remain responsible for their own rules:
  `keymist_project` owns document structure and validation,
  `keymist_project_io` owns the file format and atomic I/O, and `keymist_media`
  owns source metadata and probing. Obstacles to a clean layer are fixed in the
  layer that owns them rather than duplicated here.

Implemented services and models:

| Component | Public header | Responsibility |
| --- | --- | --- |
| `ProjectSession` | `keymist/application/ProjectSession.h` | Owns the one active `ProjectDocument`, optional file path, dirty bit, application version, injected clock, and last validation report. Implements create/open/save/save-as/close, unsaved-change protection, and transactional `replaceProject()`. |
| `MediaImportService` | `keymist/application/MediaImportService.h` | Coordinates request validation, media probing, `MediaSource` and `MediaAsset` construction, and commit into the active project without owning project or probe state. |
| `TimelineService` | `keymist/application/TimelineService.h` | Coordinates the sequence-level timeline operations that exist today (add and remove empty sequence) through a project candidate copy and `ProjectSession::replaceProject()`. |
| `ApplicationServices` | `keymist/application/ApplicationServices.h` | Explicit composition object owning `ProjectSession`, `ProbeService`, `MediaImportService`, and `TimelineService` in dependency order. |
| `ApplicationError.h` | `src/application/src/ApplicationError.h` (private) | Builds application-module errors and summarizes `ValidationReport` errors into an `Error` detail. |

The general API surface is intentionally small and Qt-free. Services are
single-owner values: they are not thread-safe, they have no internal locks, and
they must be used on the thread that owns the session, except for the documented
worker-thread preparation callback in `MediaImportService`. There is no global
service accessor, event bus, or dependency-injection container; consumers
receive references from the composition root.

There are no project, media, or timeline commands registered in the application
yet because there is no user-facing project, media-library, or timeline UI
workflow yet. `ApplicationCommands` continues to register only the real
Settings and Exit commands. The command-to-service bridge is exercised by tests
using an explicit handler and availability provider; future command definitions
can follow that pattern without adding placeholder commands.

## 2. Dependency structure and ownership

`ApplicationServices` owns its dependencies by value and builds them in this
declaration order:

```text
ProjectSession
  -> ProbeService (owns ProbeBackend and worker pool)
       -> MediaImportService (borrows ProjectSession and ProbeService)
  -> TimelineService (borrows ProjectSession)
```

Construction order is `ProjectSession`, `ProbeService`, `MediaImportService`,
`TimelineService`. Destruction is the reverse:

```text
TimelineService -> MediaImportService -> ProbeService -> ProjectSession
```

This guarantees that no borrowing service outlives the project session or probe
service, and that probe workers are stopped and joined before the session they
cannot legally access is released. `ApplicationServices` is non-copyable and
non-movable; accessors return references to the owned services.

The module dependency direction is:

```text
app            -> application, ui, configuration, lifecycle, commands, core
ui             -> commands, application, core, Qt6::Widgets
application    -> project_io, project, media, core
configuration  -> application, core, Qt6::Core (private)
project_io     -> project, media, core
project        -> media, core
media          -> core
commands       -> core
core           -> C++ standard library only
```

`keymist_application` links `keymist_project_io`, `keymist_project`,
`keymist_media`, `keymist_core`, and the shared compile options. It does not
depend on `keymist_commands`, `keymist_ui`, `keymist_configuration`, Qt, or
`keymist_app`. It contains the Qt-free settings contract
(`ApplicationSettingsGateway`, `ApplicationSettingsValues`) and `SettingsDraft`
alongside the project/media services; `keymist_configuration` is the
infrastructure adapter that implements the gateway over `QSettings`, and
`keymist_ui` talks only to the Qt-free contract. Command integration lives at
the application composition level, where a handler can capture an
`ApplicationServices` reference; `keymist_commands` itself remains unaware of
services.

`ApplicationServices::Dependencies` is the explicit construction input:

| Field | Purpose |
| --- | --- |
| `applicationVersion` | Recorded on newly created project metadata by `ProjectSession`. |
| `clock` | Optional `ProjectSession::Clock`; when empty, `std::chrono::system_clock::now()` is used. Tests inject a deterministic clock. |
| `probeBackend` | `std::unique_ptr<media::probe::ProbeBackend>` transferred to `ProbeService`. |
| `probeConfig` | `ProbeService::Config`, including worker-thread count and queue/cache bounds. |

In `src/app`, `Application` owns one `std::unique_ptr<ApplicationServices>`.
Startup parses the compiled application version, creates the services with the
real `FfprobeBackend`, and logs the successful stage. Shutdown resets the
aggregate through its lifecycle cleanup action, which stops probe workers before
releasing the rest of the application state.

## 3. Project lifecycle

`ProjectSession` is the explicit owner of mutable project state for one
application session.

| Member | Meaning |
| --- | --- |
| `document_` | Optional active `ProjectDocument`. `project()` returns a read-only pointer or `nullptr`; all mutation goes through the session or services. |
| `filePath_` | Optional path of the last successful open or save. A new unsaved project has no path. |
| `modified_` | Dirty bit. A newly created project starts modified because it has no file yet; open and save clear it; `replaceProject()` marks it modified only when the candidate differs. |
| `validationReport_` | Report from the last committed open, mutation, or save. Warnings are retained; errors never reach an active session. |
| `applicationVersion_` | Version used when creating new project documents. |
| `clock_` | Optional injected clock used for `currentTime()`, new project timestamps, and save metadata updates. |

### 3.1 Operations

| Operation | Behavior |
| --- | --- |
| `createNew(name, discardUnsavedChanges = false, rootBinName = "Media")` | Rejects a modified active project with `OperationCancelled` unless discarding. Delegates document creation to `ProjectDocument::createEmpty(currentTime(), applicationVersion, rootBinName)`, validates the document, and commits it with modified state, no path, and the new validation report. Invalid names or root bin names are rejected without changing the current project. |
| `open(path, discardUnsavedChanges = false)` | Checks the unsaved-change guard first, rejects an empty path with `InvalidArgument`, then loads through `project_io::loadProject()`. Only a successful, validated load replaces state; on success the loaded path is stored, modified is false, and the loader's validation report is retained. Any failure leaves the current document, path, dirty bit, and report untouched. |
| `save()` | Requires an active project and an existing file path, otherwise fails with `ResourceUnavailable` or `InvalidArgument` respectively. Delegates to the same transactional save path as `saveAs()`. |
| `saveAs(path)` | Requires an active project and non-empty path. Saves transactionally and only on success updates the document, stores `path`, records the validation report, and clears modified. |
| `close(discardUnsavedChanges = false)` | Closing with no active project succeeds. Rejects a modified project with `OperationCancelled` unless discarding. On success releases the document, path, report, and dirty state. |
| `replaceProject(candidate)` | Service-facing transactional mutation. Requires an active project and the same project identity (`InvalidArgument` otherwise). Validates the candidate; validation errors fail with `InvalidProject` and detail summarizing the first errors and any remaining count. On success publishes the candidate and its report and marks the session modified only when `candidate != *document_`. It does not advance `modifiedAt`. |

All project saves go through `saveTo()`:

1. Copy the active document so a failure cannot partially update it.
2. When the session is modified, advance `ProjectMetadata::modifiedAt` with
   `currentTime()` through `withModifiedAt()` and `setMetadata()`. Saving a
   clean project does not change `modifiedAt`.
3. Validate the candidate with `validateProject()`. Validation errors fail
   before writing.
4. Save through `project_io::saveProject()`, which owns atomic replacement.
5. Only after the write succeeds publish the updated document and validation
   report, store the path, and clear the dirty bit.

`validate()` validates the current document without changing session state and
returns an empty report when no project is open. `currentTime()` returns the
injected clock value or `std::chrono::system_clock::now()` when no clock was
supplied.

Unsaved-change protection is centralized in `ensureCanReplace()`. A modified
active project requires an explicit discard flag for `createNew()`, `open()`,
and `close()`. The resulting error uses `ErrorCode::OperationCancelled` with the
application module and a context explaining the protected operation.

### 3.2 Failure and validation behavior

- A new project is validated before it becomes active. Validation failure in
  creation or replacement never publishes an invalid document.
- `project_io::loadProject()` rejects malformed, unsupported, or validation-
  failing files before `ProjectSession::open()` can install them.
- `save()`/`saveAs()` validate the candidate after the metadata update; a
  validation error or write failure preserves the previous document, path,
  dirty bit, and report.
- `open()` checks the unsaved-change guard before touching the filesystem, so a
  protected project returns `OperationCancelled` without a read attempt.
- A modified project whose clock moves behind its creation time can fail
  metadata validation during save; the failure leaves the project dirty and
  unsaved.

## 4. Media import

`MediaImportService` connects `ProjectSession`, `ProbeService`,
`MediaCatalog`, and `MediaLibrary`. It owns no media bytes and does not perform
probing itself.

### 4.1 Request and two-phase flow

`ImportMediaRequest` contains:

- `path`: required local media file path;
- `displayName`: optional asset display name; when absent the file name is
  derived from `path`;
- `binId`: optional target media bin; when absent the project's root bin is
  used.

Import is intentionally two-phase so callers can prepare off the project thread
and commit on the owning thread:

```text
prepareImport() / prepareImportAsync()
  validate request against the active project
  generate MediaId and MediaSourceId
  probe the file through ProbeService
  build a validated MediaSource value
  return PreparedMediaImport (or deliver it on a worker callback)
        |
        v
commitImport() on the session owning thread
  revalidate project identity, target bin, identities, source, display name
  copy ProjectDocument
  add MediaSource to MediaCatalog
  add MediaAsset to MediaLibrary with importedAt = session.currentTime()
  publish through ProjectSession::replaceProject()
```

`PreparedMediaImport` carries `projectId`, generated `mediaId` and `sourceId`,
`binId`, `displayName`, and the built `media::MediaSource`. Capturing the project
identity prevents a prepared import from being committed to a different project
that was opened or created after preparation.

### 4.2 Preparation

`prepareImport(request, options = {})` runs synchronously on the caller's
thread and returns `Result<PreparedMediaImport>`. `prepareImportAsync(request,
completion = {}, options = {})` performs the same request validation and
identity generation, then queues one path on `ProbeService::probeAsync()` and
returns `Result<std::shared_ptr<ProbeTask>>`. The completion callback is invoked
on the probe worker thread and receives `Result<PreparedMediaImport>`.

Validation before probing:

- an active project is required (`ResourceUnavailable` otherwise);
- `path` must be non-empty;
- the file name must be valid metadata text (non-empty, bounded, no control
  characters);
- the display name must satisfy the project's object-name rules, whether
  supplied or derived from the file name;
- an explicit target bin must exist in the active project (`InvalidArgument`);
- identity generation must succeed.

Preparation itself never mutates the project, its catalog, its library, or the
session's dirty bit. It constructs a `MediaSource` with `LocalFile` source type,
the probed category, a `MediaLocation` using the supplied path as original and
current path with `Available` availability, and applies the probed metadata via
`applyToMediaSource()`.

Probe failures map to the existing media probe errors and propagate without
installing anything:

| Probe condition | Result |
| --- | --- |
| Missing file or unreadable input | Underlying probe failure preserved (for example `FileNotFound`) |
| Backend process/command failure | `MediaProbeBackendFailure` or the backend's preserved error |
| Malformed probe output | `MediaProbeInvalidOutput` |
| Missing required stream metadata | `MediaProbeMissingMetadata` |
| No streams reported | `MediaProbeNoStreams` |
| Cancelled probe | `OperationCancelled` for an async task, or the cancellation error from the probe path |
| Successful probe with partial metadata | Import succeeds; `MetadataStatus::Partial` is retained on the source |
| Abnormal empty result | `InternalFailure` with context |

`PrepareImportAsync` applies the same mapping: batch failure becomes a failure,
a cancelled batch becomes `OperationCancelled` if no batch failure was
reported, an unexpected result count becomes `InternalFailure`, and exactly one
result is passed to `buildPreparedImport()`.

### 4.3 Commit

`commitImport(prepared)` must run on the session's owning thread. It performs
all revalidation before publishing and returns `ImportedMedia` with the media
id, source id, bin id, and the source's metadata status.

Rejections (all leave the project and dirty state unchanged):

- no active project (`ResourceUnavailable`);
- active project identity differs from `prepared.projectId` (`OperationCancelled`
  because the plan is stale);
- invalid media, source, or bin ids, or an invalid source whose id differs from
  `prepared.sourceId` (`InvalidArgument`);
- an invalid display name (`InvalidArgument`);
- a target bin removed since preparation (`InvalidArgument`);
- duplicate source or asset identity from the domain catalog/library (the
  domain error is preserved, for example `DuplicateMediaSource`);
- candidate project validation failure from `ProjectSession::replaceProject()`.

On success, `MediaSource` is added to the candidate's `MediaCatalog`, a
`MediaAsset` is created in the candidate's `MediaLibrary` with
`importedAt = session.currentTime()`, and the candidate is committed through
`replaceProject()`. A successful commit marks the session modified. A partial
metadata probe still imports and records `MetadataStatus::Partial`; source
availability is `Available` because the probe opened the file.

`importMedia(request, options = {})` is the synchronous convenience that calls
`prepareImport()` and `commitImport()` on the same thread.

## 5. Timeline coordination

`TimelineService` coordinates only the sequence-level timeline workflows that
the project domain implements today:

| Operation | Behavior |
| --- | --- |
| `addSequence(AddSequenceRequest{name, optional config})` | Requires an active project (`ResourceUnavailable`). Copies the active document, calls `ProjectDocument::addSequence()` with the supplied config or the project's `settings().defaultSequenceConfig()` when absent, and publishes the copy through `ProjectSession::replaceProject()`. Returns the generated `SequenceId`. Invalid names or invalid configurations fail with the domain `InvalidArgument` error and leave the project and dirty state unchanged. |
| `removeSequence(sequenceId)` | Requires an active project (`ResourceUnavailable`). Copies the active document, calls `ProjectDocument::removeSequence()`, and publishes through `replaceProject()`. The domain rejects unknown sequences and sequences that still contain markers or track clips with `InvalidArgument`, leaving the project unchanged. Removing an empty existing sequence marks the session modified and returns success. |

The service owns no sequence, track, clip, marker, link-group, or time-value
data. Basic clip add, remove, move, and trim editing and undo/redo are
implemented by `EditOperations` and `UndoHistory` in the application layer, not
by `TimelineService`. `EditOperations` borrows `ProjectSession`, copies the
active document, applies one `project::edit` operation, and publishes through
`replaceProject()`. `UndoHistory` stores reversible operations and replays them
through a caller-supplied `EditOperations`. Split, ripple, link/unlink,
multi-clip transactions, and time mapping are not implemented and deliberately
have no placeholder service methods. See [Module interfaces](MODULE_INTERFACES.md)
and [ADR 0002](../decisions/0002-timeline-edit-command-undo-boundaries.md).

## 6. Errors and propagation

Application services reuse the existing `ErrorCode` values in `keymist_core`;
no new application-specific error codes are added. Newly created errors use
module name `application`. Errors originating in `keymist_project`,
`keymist_project_io`, or `keymist_media` keep their original code, category,
severity, module, and location; callers add context with `withContext()` as the
error crosses service boundaries.

| Situation | Error code | Module / notes |
| --- | --- | --- |
| Operation requires an open project but none is active | `ResourceUnavailable` | `application` |
| Modified project would be replaced/closed without discard | `OperationCancelled` | `application` |
| Async media probe cancelled | `OperationCancelled` | `application` (or preserved probe cancellation where produced upstream) |
| Prepared import belongs to a different project | `OperationCancelled` | `application` |
| Empty path, empty or invalid display/sequence name, invalid config, unknown bin, invalid prepared values, wrong identity in `replaceProject` | `InvalidArgument` | `application` for service validation; underlying domain error preserved for domain checks |
| Candidate or new project fails validation | `InvalidProject` | `application`; detail summarizes error issues |
| Save without a file path | `InvalidArgument` | `application` |
| Save/load file failures, malformed/unsupported project files | Underlying `project_io` codes such as `FileNotFound`, `ProjectFileInvalid`, `FileWriteFailed` | Preserved with added context |
| Probe backend, normalization, missing metadata, or no streams failures | Underlying media probe codes such as `MediaProbeBackendFailure`, `MediaProbeInvalidOutput`, `MediaProbeMissingMetadata`, `MediaProbeNoStreams` | Preserved with added context |
| Duplicate media source or domain catalog/library rejection | Domain code such as `DuplicateMediaSource` | Preserved with added context |
| Unexpected probe result shape | `InternalFailure` | `application` |

Expected failures are returned as `Result` values and are not logged while
propagating. The caller (command adapter or UI boundary) decides whether to
report an error to the user.

`detail::validationFailureDetail()` walks a `ValidationReport` in order, skips
warnings, includes at most three error issues with severity, code, message,
object id, and context, and appends `and N more validation errors` when more
exist. If a report reports errors but no detail text could be produced, a
generic fallback detail is used.

## 7. Threading, background operations, and lifetimes

- `ProjectSession`, `MediaImportService`, and `TimelineService` are single-owner
  objects. Mutating calls and `commitImport()` must run on the owning thread.
  The project document is a value with no internal locks; concurrent reads are
  safe only while no thread mutates it.
- `MediaImportService::prepareImportAsync()` is the only operation that runs
  work on another thread. It transfers validated value data (context captured
  by value, no session or project reference) into a `ProbeService` job. The
  completion callback runs on a probe worker thread, may only receive/produce
  values, and must not touch `ProjectSession`, `ProjectDocument`, catalog, or
  library state. The caller posts the prepared result to the owning thread and
  calls `commitImport()` there.
- `ProbeService` owns the bounded worker pool, queue limits, per-file timeouts,
  cancellation tokens, and worker joining. The application layer adds no second
  thread pool or async framework.
- On `ApplicationServices` destruction, `TimelineService` and
  `MediaImportService` are destroyed first, then `ProbeService` stops accepting
  work, cancels and joins its workers, and publishes terminated/cancelled
  results for queued tasks that never start. A `ProbeTask` handle that outlives
  the services can still be waited on and returns a result batch; callbacks are
  suppressed after shutdown has begun. Finally `ProjectSession` is released.
  Tests cover destroying services while a probe is running and waiting on the
  task afterward.
- No global event bus or observer system is introduced. Services report
  outcomes through return values; future UI adapters refresh from those results
  and on the owning thread. Presentation adapters that observe queued async
  work must marshal value-only results to the GUI thread with a context-bound
  invocation and verify the target widget/model still exists before updating.

## 8. Command integration pattern

Commands do not contain service logic and services are not commands. When a
user-facing operation exists, its command belongs in the command registry and
its handler delegates to a service:

- The composition root owns `ApplicationServices` and `CommandRegistry` and
  keeps both alive for the window lifetime.
- The command definition's availability provider can inspect the session
  state (for example `session.hasProject()`) and return unavailable with a
  reason instead of invoking the handler when no project is open.
- The handler captures the exact service reference it needs, invokes one
  service operation, and forwards a failure `Result` without translating its
  code. `CommandRegistry::execute()` adds its own execution context and still
  enforces context and availability checks.
- The UI adapter only triggers the registry and displays reported errors; it
  does not call services behind the registry's back for command behavior.

Today `ApplicationCommands` registers only `application.settings.open` and
`application.exit`. `CommandIntegrationTest` demonstrates the bridge with a
temporary registry and explicit `TimelineService` reference: availability gates
execution when no project is open, execution adds a sequence and marks the
session modified, and a service failure propagates through the command result
without mutating the project. No fake project, media, or timeline commands are
registered in the application.

## 9. Startup and shutdown integration

In `Application::startUp()` the startup sequence is:

1. runtime environment
2. logging
3. configuration
4. **application services** (required)
5. commands
6. main window
7. shutdown handlers
8. `markReady()`, `markRunning()`, show window, enter event loop

`initializeApplicationServices()` parses `ApplicationMetadata::version`,
constructs `ApplicationServices::Dependencies` with the parsed version and a
`media::probe::FfprobeBackend`, and stores the aggregate in
`applicationServices_`. A version parse failure returns a structured error and
stops startup. The cleanup action `shutdownApplicationServices()` resets the
aggregate.

Cleanup runs in reverse order: main window, commands, application services,
configuration, logging. The application services cleanup is a required step
before configuration and logging are released, so worker shutdown and session
release happen while logging is still available. See
[Application lifecycle](APPLICATION_LIFECYCLE.md) for the complete state machine
and cleanup rules.

The services are constructed and owned but the current application does not
automatically create or open a project, and the existing UI has no project,
media-import, or timeline controls yet. That keeps startup non-destructive and
preserves the existing minimal window behavior.

## 10. Testing strategy

Application tests live in `tests/application/`, build the Qt-free
`keymist_application_tests` target, and link `keymist_application`,
`keymist_commands` (for the command bridge test), `keymist_project_io`,
`keymist_project`, `keymist_media`, `keymist_core`, `keymist_compile_options`,
`keymist_test_support`, and GoogleTest. They run in both Debug and Release
without Qt or a display.

The tests use `TemporaryDirectory` for isolated files, an injected deterministic
clock, and an in-process `FakeProbeBackend` modeled on the media probe test
support. They never touch real user project directories or require external
media tools. Probe payloads cover valid video JSON (`Detected`), partial video
JSON (`Partial`), malformed JSON, missing required metadata, and no-streams JSON;
a blocking backend covers cancellation and pending-work destruction.

Coverage by suite:

- `ApplicationSettingsTest`: Qt-free `SettingsDraft` workflow against a fake
  `ApplicationSettingsGateway` (baseline, dirty tracking, revert, defaults,
  validation, apply, clear-list, read-only rejection, failure rollback).
- `ProjectSessionTest`: starts closed; rejects operations without a project;
  creates valid projects and tracks dirty state; rejects invalid names/root bin
  atomically; guards modified projects on create/open/close; saves and reloads
  identically; advances `modifiedAt` only for modified saves; handles save
  without path, invalid/missing parent, clock going backward, and failed
  `saveAs`; opens valid/missing/malformed files; checks identity and candidate
  validation in `replaceProject`; idempotent close.
- `MediaImportServiceTest`: synchronous import commits source and asset with
  timestamp; explicit display name and nested bin; invalid requests without
  probing; probe/metadata failures leave project unchanged; partial metadata
  succeeds; async preparation runs off thread and commits on owner; async
  invalid request and cancellation; stale plan after close/create; target bin
  removal; tampered prepared values and duplicate commit rejection.
- `TimelineServiceTest`: rejects operations without a project; adds default and
  explicit-config sequences; rejects invalid name/config and unknown removal
  without mutation; removes an empty sequence and marks dirty; refuses removal
  of non-empty sequences; persists/reloads through project I/O.
- `CommandIntegrationTest`: registry availability gate prevents invocation when
  no project is open; handler delegates to `TimelineService`; service failure
  propagates through command execution with no mutation.
- `ApplicationServicesTest`: explicit dependency wiring shares the owned
  session/probe/service instances; version and clock propagate; independent
  instances own independent projects; destroying services with a blocking probe
  joins workers and returns a waitable cancelled/terminated task result.

There is deliberately no test for Qt UI controls wired to project/media/timeline
services because those controls do not exist yet. When they are added, keep
service tests headless and add adapter tests following the existing UI test
strategy.

## 11. Current limitations and future work

- The application services are not yet exposed through public `Application`
  accessors or used by user-facing project/media/timeline UI. The executable
  integration in `src/app` is written and links `keymist_application`, but the
  local cached builds here use `KEYMIST_BUILD_APP=OFF` and no Qt installation was
  available to compile or exercise the Qt application target.
- No project commands, media-import commands, or timeline commands are
  registered yet. They should be added only with real UI workflows and should
  delegate to services using the pattern in section 8. The command context does
  not yet declare project/media/timeline roots; add them when those models
  become active in the application.
- Timeline coordination is limited to adding and removing empty sequences.
  Basic clip add/remove/move/trim and bounded undo/redo exist separately in
  `EditOperations` and `UndoHistory`, without registered commands or UI yet.
  Split, ripple, link/unlink, multi-clip transactions, and time mapping belong
  in future domain and service work rather than placeholder APIs.
- Media import prepares one local file at a time. Batch import, UI progress
  reporting, relinking, and background commit orchestration should be designed
  when those workflows exist; any async result must still return to the owning
  thread before mutating the project.
- Project session state such as recent files, autosave, and crash recovery are
  application concerns not implemented yet. They should use `ProjectSession`
  and `ConfigurationService` explicitly rather than introducing global state.
- Async completion delivery to a Qt event loop (posting from the probe worker
  callback to the owning thread) is not wired yet because no UI workflow uses
  it; the service contract already keeps the worker callback value-only.
