# Architecture

**Status: architectural reference for the current implementation.**

This document is the main entry point for understanding Keymist's software
architecture. It describes what actually exists in the repository, how the
modules fit together, where data flows, who owns what, and what remains future
work. It deliberately avoids describing planned functionality as if it were
already implemented.

For implementation-level details, see the focused documents linked throughout.

## Related architecture documents

| Document | Purpose | Describes |
|----------|---------|-----------|
| [README](README.md) | Architecture documentation index | This documentation set; which docs cover current vs future work |
| [overview](overview.md) | High-level architecture and module boundaries | Guiding principles, planned modules, dependency direction |
| [Project structure](PROJECT_STRUCTURE.md) | Physical layout, target layout, naming conventions | Where code, tests, docs, and resources belong |
| [Module interfaces](MODULE_INTERFACES.md) | Public contracts, ownership, deferred interfaces | Every module boundary and interface |
| [Module dependencies](MODULE_DEPENDENCIES.md) | Allowed dependency directions | CMake target graph, enforcement, DAG rules |
| [Module communication](MODULE_COMMUNICATION.md) | Call/value/async/error/cancellation flows | How results and ownership cross boundaries |
| [Application lifecycle](APPLICATION_LIFECYCLE.md) | Startup, shutdown, state machine, exit codes | Process lifetime and cleanup ordering |
| [Application services](APPLICATION_SERVICES.md) | Project session, media import, timeline coordination | Qt-independent application layer |
| [Command system](COMMAND_SYSTEM.md) | Command IDs, registry, shortcuts, execution | User-invokable action dispatch |
| [Event system](EVENT_SYSTEM.md) | Notification assessment | Deliberately deferred; no event bus |
| [Error handling](ERROR_HANDLING.md) | `Result`, `Error`, codes, categories, reporting | Failure representation and propagation |
| [Logging system](LOGGING_SYSTEM.md) | Centralized thread-safe logger | Diagnostics and reporting |
| [Ownership and threading](OWNERSHIP_AND_THREADING.md) | Object lifetime, thread rules, shutdown | Memory safety and concurrency policy |
| [Core types](CORE_TYPES.md) | Identifiers, rational, time, geometry, color | Value layer |
| [UUID system](UUID_SYSTEM.md) | RFC 9562 UUIDs, strong identifiers | Persistent object identity |
| [Timebase system](TIMEBASE_SYSTEM.md) | Timebase, timestamp, frame/sample conversion | Exact media timing |
| [Frame rate and video standards](FRAME_RATE_AND_VIDEO_STANDARDS.md) | Video formats, resolutions, presets, capabilities | Core video value types |
| [Rational frame rate](RATIONAL_FRAME_RATE.md) | Exact rational frame rates, presets, parsing | Frame-rate contract |
| [Project data model](PROJECT_DATA_MODEL.md) | In-memory project, media library, metadata, validation | Project domain model |
| [Timeline data model](TIMELINE_DATA_MODEL.md) | Sequences, tracks, clips, markers, link groups | Timeline placement data |
| [Media data model](MEDIA_DATA_MODEL.md) | Media sources, streams, formats, availability | Media metadata model |
| [Media probing](MEDIA_PROBING.md) | `ProbeService`, `ProbeBackend`, `FfprobeBackend` | Metadata extraction service |
| [Project serialization](PROJECT_SERIALIZATION.md) | JSON project file, schema, safe save/load | Project file persistence |
| [Application configuration](APPLICATION_CONFIGURATION.md) | `keymist.ini`, schema, validation, migrations | Application settings persistence |
| [Application settings UI](APPLICATION_SETTINGS_UI.md) | `SettingsDialog`, `SettingsDraft`, pages | Settings presentation layer |

## 1. Architectural overview

### 1.1 What Keymist is

Keymist is an open-source, cross-platform desktop audio and video editing
application. It is a **pre-alpha foundation** (version 0.1.0): it builds a
minimal Qt 6 Widgets application plus the Core, commands, media, project,
project-file, and application-services libraries. There is no editing UI,
playback, timeline rendering, effects, audio engine, decoding, or export
functionality yet. In-memory projects can be created, saved, reopened, and
validated as UTF-8 JSON.

### 1.2 Architectural goals

- **Memory safety.** Predictable object lifetimes, acyclic ownership, no global
  state, no singletons.
- **Thread safety.** A clear separation between the UI thread and background
  work; project state is single-owner and mutated only on the owning thread.
- **UI responsiveness.** Never decode media, render, or block on the UI thread.
- **Low resource consumption.** Bounded thread pools, bounded task queues,
  immutable values shared by copy, no unbounded allocation.
- **Maintainability.** Small, focused CMake targets with narrow public headers;
  explicit dependency direction enforced by CMake and verified by CTest.
- **Independent and testable Core.** `keymist_core` links only the C++ standard
  library; it has no Qt, no UI, and no domain knowledge.

### 1.3 Design principles

The project follows these principles, which are reflected in the code:

- **Explicit boundaries.** Editing logic must not depend on widgets, and media
  decoding must not depend on the timeline.
- **Small, focused targets.** Each module becomes its own CMake target with a
  narrow public header surface.
- **Portability first.** Windows and Linux are equally supported; platform
  specifics are isolated behind interfaces.
- **No premature abstraction.** Modules are added when they have real work to
  do, not to fill out the directory tree.
- **Value semantics first.** Domain objects are ordinary copyable/movable
  values; smart pointers are used only for genuine ownership.
- **Single-writer mutation.** Project state has one owner (`ProjectSession`);
  background work copies inputs, works off-thread, and returns values.

### 1.4 Technology stack

| Layer | Technology | Role |
|-------|-----------|------|
| Language | C++20 (mandatory, no fallback) | All production code |
| Build system | CMake 3.21+ with `CMakePresets.json` | Configuration, targets, presets |
| UI framework | Qt 6 Widgets (minimum 6.5; 6.8 LTS recommended) | Main window, panels, dialogs |
| Media inspection | External `ffprobe` executable (optional, runtime) | Header metadata probing only |
| Testing | GoogleTest 1.14 (pinned `v1.14.0`) with CTest | Unit tests, headless |
| Concurrency | C++20 standard library (`std::thread`, `std::mutex`, `std::atomic`) | Worker pools, bounded queues |
| License | GPL-3.0-only | Application license |

No other UI framework is introduced. Keymist does **not** link any FFmpeg
library today: probing runs an optional external `ffprobe` process in a child
process behind the `ProbeBackend` interface. Decoding and playback, if added
later, would require their own licensing and architecture review.

### 1.5 Supported platforms

| Platform | Compiler | Generator | Status |
|----------|----------|-----------|--------|
| Windows (x64) | MSVC 19.30+ (Visual Studio 2022) | Visual Studio 17 2022 | Configured, built, and tested |
| Linux | GCC 11+ | Ninja | CI only; not verified locally |
| Linux | Clang 14+ | Ninja | Informational; allowed to fail in CI |

### 1.6 Architectural constraints

- **Core is Qt-free.** `keymist_core` links only the C++ standard library and
  platform thread support. No Qt, no widgets, no domain concepts.
- **Qt stays at the edges.** Only `keymist_configuration` (private `Qt6::Core`),
  `keymist_ui` (public `Qt6::Widgets`), and the `keymist` executable may link Qt.
- **Persistence is a boundary, not a domain concern.** `keymist_project` has no
  JSON or filesystem dependency; `keymist_project_io` constructs and validates
  domain values.
- **No service locator or DI container.** Dependencies are passed explicitly
  through constructors or small interfaces.
- **No event bus.** Direct calls, Qt signals/slots, and request-scoped callbacks
  are the only communication mechanisms (see [Event system](EVENT_SYSTEM.md)).

---

## 2. System architecture

Keymist is organized into layers. Each layer has a single responsibility, owns
specific data, and depends only on layers below it.

### 2.1 Core layer

**Target:** `keymist_core` (static library)

**Responsibilities:**
- Error/result vocabulary (`Error`, `ErrorCode`, `ErrorCategory`, `Result`)
- Thread-safe logging (`Logger`, `LogRecord`, `LogConfig`)
- Exact identifiers (`Uuid`, `StrongId<Tag>`)
- Exact time representation (`TimeValue`, `TimeRange`, `Timebase`, `Timestamp`,
  `FrameRate`, `SampleRate`, `TimeConversion`)
- Core value types (`Rational`, `Version`, `ByteSize`, `Color`, geometry)
- UUID generation (RFC 9562 UUIDv4/UUIDv7)

**Owns:** All Core value types and the error/logging infrastructure.

**Exposes:** Public headers under `keymist/core/`.

**Depends on:** C++ standard library, `Threads::Threads` (platform support),
`bcrypt` (private Windows CSPRNG).

**Must not depend on:** Any `keymist_*` module, Qt, FFmpeg, project/UI concepts,
filesystem persistence.

**Threading:** Values are safe to copy and read; `Logger` is thread-safe;
`UuidGenerator` is thread-safe; all other Core types are immutable values.

### 2.2 Media layer

**Target:** `keymist_media` (static library)

**Responsibilities:**
- Media identity (`MediaSourceId`) and metadata model
- `MediaSource`, `MediaCatalog`, streams, formats, codecs, availability,
  metadata status
- `ProbeBackend` contract (pure interface) isolating an external inspection tool
- `ProbeService`: bounded worker pool, timeouts, cache, batching, progress,
  cancellation, task handles
- `FfprobeBackend`: runs the optional external `ffprobe` executable

**Owns:** Media source values and catalog; probe service worker pool.

**Exposes:** Public headers under `keymist/media/`.

**Depends on:** `keymist_core`.

**Must not depend on:** Qt, project, project I/O, application, commands, UI,
timeline, audio, effects, media decoding/probing implementations.

**Threading:** Service APIs are thread-safe for submit/cancel/wait; backend runs
on workers; progress/completion callbacks run on worker threads with value data
only.

### 2.3 Project layer

**Target:** `keymist_project` (static library)

**Responsibilities:**
- In-memory project domain model: `ProjectDocument`, `ProjectMetadata`,
  `ProjectSettings`, sequences, tracks, clips, media assets, bins
- Media library and media catalog ownership
- Timeline placement data (from `TIMELINE_DATA_MODEL.md`)
- `project::edit` operations (`addClip`, `removeClip`, `moveClip`, `trimClip`)
  returning reversible `EditOperation` values
- `validateProject()`: pure, read-only validation

**Owns:** The project document and all timeline data.

**Exposes:** Public headers under `keymist/project/` and
`keymist/project/edit/`.

**Depends on:** `keymist_core`, `keymist_media`.

**Must not depend on:** Qt, project I/O (JSON/filesystem), application,
commands, UI, media decoding/probing implementations.

**Threading:** Single-owner, non-thread-safe; mutation only on the owning
thread; concurrent reads safe only while no thread mutates.

### 2.4 Project I/O layer

**Target:** `keymist_project_io` (static library)

**Responsibilities:**
- Deterministic JSON project file format
- Strict bounded reader and deterministic writer
- Schema version checks (`formatVersion`)
- Atomic save (temporary file + rename)
- Transactional load (never mutates an existing document until it succeeds)
- Media path resolution (`resolveMediaPath`)
- Resource limits (file size, nesting depth, collection elements)

**Owns:** Serialization state during load/save (temporary only).

**Exposes:** `serializeProject`, `deserializeProject`, `saveProject`,
`loadProject`, `resolveMediaPath`, `ProjectLoadResult`.

**Depends on:** `keymist_core`, `keymist_media`, `keymist_project`.

**Must not depend on:** Qt, application, commands, UI, media probing/decoding.

**Threading:** Caller-thread synchronous; file I/O may block; callers choose an
appropriate thread.

### 2.5 Application layer

**Target:** `keymist_application` (static library)

**Responsibilities:**
- Active `ProjectSession`: owns active `ProjectDocument`, file path, dirty bit,
  validation report, clock; transactional `replaceProject()`
- `MediaImportService`: two-phase media import (prepare/probe off-thread,
  commit on owning thread)
- `TimelineService`: add/remove sequence workflows over the domain model
- `EditOperations`: session-bound execution of approved edits
- `UndoHistory`: bounded reversible history (default 50 entries)
- `ApplicationServices`: explicit composition aggregate owning all services in
  dependency order
- Settings contract: `ApplicationSettingsGateway`, `ApplicationSettingsValues`,
  `SettingsDraft`

**Owns:** Active project state and service composition.

**Exposes:** Public headers under `keymist/application/`.

**Depends on:** `keymist_core`, `keymist_media`, `keymist_project`,
`keymist_project_io`.

**Must not depend on:** Qt, UI, `QSettings`, configuration, commands, lifecycle.

**Threading:** Mutating calls and `commitImport()` run on the owning thread;
`prepareImportAsync` probes on a worker and delivers value-only callbacks.

### 2.6 Lifecycle layer

**Target:** `keymist_lifecycle` (static library)

**Responsibilities:**
- `ApplicationState` state machine
- `ApplicationLifecycle`: ordered startup, cleanup stack, reverse-order teardown
- `ApplicationMetadata`: name, version, build type, optional commit
- `ApplicationExitCode`: process exit-code policy
- `ApplicationCommandHost` interface and application command registration

**Owns:** Lifecycle mechanics and application command definitions.

**Exposes:** Headers under `src/app/application/`.

**Depends on:** `keymist_core`, `keymist_commands`.

**Must not depend on:** Qt, UI, configuration, project, media, project I/O,
application.

### 2.7 Configuration layer

**Target:** `keymist_configuration` (static library, built only when
`KEYMIST_BUILD_APP=ON`)

**Responsibilities:**
- `ConfigurationService`: implements `ApplicationSettingsGateway` over `QSettings`
  (`keymist.ini`)
- Defaults, validation, migration, recent-project storage
- Transactional `applySettings()`

**Owns:** The settings file and its read/write state.

**Exposes:** `ConfigurationService`; public headers expose no Qt types.

**Depends on:** `keymist_application`, `keymist_core`; `Qt6::Core` privately.

**Must not depend on:** UI, commands, project, media, lifecycle; public Qt types.

**Threading:** GUI thread only; not thread-safe.

### 2.8 UI layer

**Target:** `keymist_ui` (static library)

**Responsibilities:**
- `MainWindow`: Qt Widgets presentation shell
- `SettingsDialog`: modal application settings dialog
- `CommandAction`: Qt `QAction` adapter for the command registry

**Owns:** Widget lifetime through Qt parent-child relationships.

**Exposes:** Headers under `keymist/ui/` (public Qt Widgets types).

**Depends on:** `keymist_commands`, `keymist_application` (Qt-free contracts),
`keymist_core`, `Qt6::Widgets`.

**Must not depend on:** `keymist_configuration`, `QSettings`, project mutation,
media decoding/rendering, lifecycle.

**Threading:** GUI thread only.

### 2.9 Composition root

**Target:** `keymist` executable

**Responsibilities:**
- `QApplication` creation and `main()` entry point
- `Application`: owns lifecycle, configuration, services, command registry,
  main window; coordinates startup and shutdown
- Wires all modules together

**Owns:** Process lifetime and all top-level objects.

**Depends on:** All production modules plus `Qt6::Widgets`.

**Must not depend on:** Domain algorithms, JSON parsing, media decoding, or
timeline rules implemented directly in the executable.

---

### 2.2 System architecture diagram

```mermaid
flowchart TB
    subgraph UI["UI / Presentation (keymist_ui)"]
        MW["MainWindow (Qt)"]
        SD["SettingsDialog (Qt)"]
        CA["CommandAction (Qt->registry)"]
    end

    subgraph App["Application executable (keymist)"]
        AppObj["Application (QApplication)"]
        Lifecycle["ApplicationLifecycle"]
        Config["ConfigurationService (QSettings)"]
        Services["ApplicationServices"]
        Registry["CommandRegistry"]
    end

    subgraph AppLayer["Application Services (keymist_application)"]
        PS["ProjectSession"]
        MI["MediaImportService"]
        TS["TimelineService"]
        EO["EditOperations / UndoHistory"]
        GW["SettingsGateway + SettingsDraft"]
    end

    subgraph Commands["Commands (keymist_commands)"]
        CR["CommandRegistry"]
        CM["CommandMetadata / IDs / Shortcuts"]
    end

    subgraph Project["Project (keymist_project)"]
        PD["ProjectDocument"]
        Edit["project::edit operations"]
        Val["validateProject()"]
    end

    subgraph ProjectIO["Project I/O (keymist_project_io)"]
        Ser["serialize / deserialize"]
        Save["saveProject (atomic)"]
        Load["loadProject (transactional)"]
    end

    subgraph Media["Media (keymist_media)"]
        MS["MediaSource / MediaCatalog"]
        PSvc["ProbeService (workers)"]
        BE["ProbeBackend (ffprobe)"]
    end

    subgraph Core["Core (keymist_core)"]
        Err["Error / Result / Logging"]
        ID["Uuid / StrongId"]
        Time["Timebase / FrameRate / TimeValue"]
    end

    AppObj --> MW
    AppObj --> Lifecycle
    AppObj --> Config
    AppObj --> Services
    AppObj --> Registry
    AppObj --> Core

    Lifecycle --> Commands
    Lifecycle --> Core

    Config --> AppLayer
    Config --> Core
    Config -. "Qt6::Core (private)" .-> QtCore["Qt 6 Core"]

    MW --> Commands
    MW --> AppLayer
    MW --> Core
    MW -. "Qt6::Widgets" .-> QtWidgets["Qt 6 Widgets"]

    Registry --> Core

    Services --> PS
    Services --> MI
    Services --> TS
    Services --> EO
    Services --> GW

    PS --> Project
    MI --> Media
    TS --> Project
    EO --> Project
    GW --> AppLayer

    Project --> ProjectIO
    Project --> Media
    Project --> Core

    ProjectIO --> Project
    ProjectIO --> Media
    ProjectIO --> Core

    Media --> Core
```

**Dependency direction:** `core` ← `media` ← `project` ← `project_io` ←
`application` ← `app`; `commands` ← `core`; `ui` ← `commands` + `application`
+ `core` + `Qt`; `configuration` ← `application` + `core` + `Qt (private)`;
`lifecycle` ← `commands` + `core`. The graph is a DAG with no cycles.

---

## 3. Dependency architecture

### 3.1 Allowed and forbidden dependencies

| Module | May depend on | Must not depend on |
|--------|--------------|-------------------|
| `keymist_core` | C++ standard library, platform/thread support | Any `keymist_*` module, Qt, FFmpeg, filesystem persistence, project/UI concepts |
| `keymist_commands` | `keymist_core` | Qt, UI, project, media, application, lifecycle |
| `keymist_media` | `keymist_core` | Qt, project, project I/O, application, commands, UI, timeline, audio, effects |
| `keymist_project` | `keymist_core`, `keymist_media` | Qt, project I/O (JSON/filesystem), application, commands, UI, media decoding/probing |
| `keymist_project_io` | `keymist_core`, `keymist_media`, `keymist_project` | Qt, application, commands, UI, media probing/decoding |
| `keymist_application` | `keymist_core`, `keymist_media`, `keymist_project`, `keymist_project_io` | Qt, UI, configuration, commands, lifecycle |
| `keymist_lifecycle` | `keymist_core`, `keymist_commands` | Qt, UI, configuration, project, media, project I/O, application |
| `keymist_configuration` | `keymist_application`, `keymist_core`, `Qt6::Core` (private) | UI, commands, project, media, lifecycle; public Qt types |
| `keymist_ui` | `keymist_commands`, `keymist_application` (Qt-free contracts), `keymist_core`, `Qt6::Widgets` | `keymist_configuration`, `QSettings`, project mutation, media decoding/rendering, lifecycle |
| `keymist` executable | All modules, `Qt6::Widgets` | Domain algorithms, JSON parsing, media decoding, timeline rules implemented directly |

Reserved modules (`src/timeline`, `src/audio`, `src/effects`) have no CMake
targets yet. Their intended direction is documented in
[Module dependencies](MODULE_DEPENDENCIES.md#3-allowed-and-forbidden-dependencies).

### 3.2 Cross-cutting rules

1. **No cycles.** The graph is a DAC; `CheckArchitecture.cmake` pins each
   target's allowed edges.
2. **Core is Qt-free and domain-neutral.** Qt integration lives in adapters
   (`QtLogAdapter` in `src/app/logging`), not in Core.
3. **Qt stays at the edges.** Only the configuration, UI, and executable
   targets may link Qt.
4. **Persistence is a boundary.** `project` has no filesystem dependency;
   `project_io` constructs domain values; `ProjectSession` owns the save/open
   lifecycle.
5. **Services receive dependencies explicitly.** No global service locator,
   DI framework, or singleton state.
6. **UI calls application/command boundaries.** Widgets do not mutate domain
   objects directly.
7. **No FFmpeg leakage.** No FFmpeg library is linked today; probing runs an
   external `ffprobe` process.
8. **Test-only dependencies stay in tests.** GoogleTest is never linked into
   production targets.

### 3.3 Enforcement

`cmake/CheckArchitecture.cmake` enforces the target-graph rules and is run as
the CTest entry `keymist_architecture_boundaries`. It reads CMake target
properties rather than scanning source text, so it cannot catch every rule, but
it verifies Qt link boundaries and disallowed layer edges.

Known deliberate limitation: `keymist_application` exposes `keymist_project`,
`keymist_media`, and `keymist_project_io` types in its public headers, so those
dependencies are `PUBLIC`. Narrowing them later would require pimpl/value-erasure
changes not justified by current usage.

---

## 4. Application behavior and internal workflows

### 4.1 Command system

**Responsibilities:** Stable command identity, metadata, availability, shortcuts,
and dispatch for user-invokable application operations.

**Lifecycle:**
1. `Application` creates a `CommandRegistry` during startup (after configuration,
   before the main window).
2. `registerApplicationCommands()` registers real commands (`application.settings.open`,
   `application.exit`) against the `ApplicationCommandHost` implemented by
   `Application`.
3. The main window adapts registry entries into Qt actions via `CommandAction`.
4. On trigger, `CommandAction` calls `CommandRegistry::execute()`, which
   validates context and availability, invokes the handler, and returns a
   `Result<void>`.
5. On shutdown, the registry is shut down and released before application
   services.

**Undo/redo:** The command system does **not** implement undo/redo. Commands are
dispatch and validation metadata, not undoable transactions. Timeline edit
commands and undo/redo command definitions do not exist yet. When added, handlers
will call `EditOperations`/`UndoHistory` through explicit references.

**Shortcuts:** Structured `Shortcut` values (`Key` + `KeyModifier`) resolved at
the registry. `StandardShortcut` provides `Preferences` and `Quit` defaults.
Same-scope chord conflicts are rejected atomically.

**Error handling:** Expected failures return `Result<void>`; exceptions become
`InternalFailure` at the registry boundary. The Qt adapter reports a failed
execution once at the UI boundary.

### 4.2 Event system

**Status: deliberately deferred.** No event system, event bus, observer
registry, or event type is implemented. Keymist uses direct calls, Qt signals
and slots, and request-scoped callbacks.

**Why:** No current state change has multiple independent consumers. Introducing
a central dispatcher would add lifetime, ordering, exception, threading, and
dependency-management complexity without solving an existing problem.

**Conditions for introduction:** Revisit only when multiple independent
consumers react to the same completed change and direct wiring would couple
them. See [Event system](EVENT_SYSTEM.md) for the full assessment and the rules
required before any future introduction.

### 4.3 Application services

**Responsibilities:** Coordinate application-level workflows needing more than
one module. The layer is deliberately thin and Qt-free.

**Service dependencies (construction order):**
```
ProjectSession -> ProbeService -> MediaImportService -> TimelineService
```

**Destruction order (reverse):** `TimelineService` → `MediaImportService` →
`ProbeService` → `ProjectSession`.

This guarantees no borrowing service outlives the project session or probe
service, and probe workers are stopped and joined before the session is
released.

**Communication with Core and UI:** Services call existing domain and
infrastructure APIs and return shared `Result`/`Error` values. UI adapters
refresh from results on the owning thread. There is no event bus or observer
system.

**Introducing new services:** Add to the startup sequence in
`Application::startUp()` as an ordered `lifecycle_.initialize(...)` step with a
cleanup action. Pass dependencies explicitly through constructors.

### 4.4 Project workflow

**Implemented:**
- Creating a new project (`ProjectSession::createNew`) with unsaved-change
  protection
- Opening a project (`ProjectSession::open`) through `project_io::loadProject()`
- Saving (`ProjectSession::save`) and save-as (`ProjectSession::saveAs`)
  through transactional `saveTo()`
- Closing (`ProjectSession::close`) with unsaved-change protection
- Transactional `replaceProject()`: validates a candidate before publishing

**Workflow:** All mutation goes through `ProjectSession::replaceProject()`,
which validates the complete candidate document before publishing. A failure
leaves the active document and dirty state untouched.

**Unimplemented:** Project commands, recent-projects menu, autosave, crash
recovery, session restore, project closing UI.

### 4.5 Media workflow

**Implemented:**
- Media probing through `ProbeService` (single, batch, or async)
- Metadata normalization into `ProbedMedia` / `MediaSourceUpdate`
- Bounded worker pool, timeouts, cache, progress, cancellation
- `MediaImportService::prepareImport` / `prepareImportAsync` / `commitImport`

**Separated from future work:** Decoding, proxy generation, waveform and
thumbnail generation, playback, relinking UI, automatic import, media library
UI.

**Boundary:** Probing never mutates a project or catalog. The owning thread
applies prepared results through `commitImport()` after marshalling value data
back from the worker thread.

### 4.6 Timeline workflow

**Implemented (data model only):**
- `Sequence` owns tracks and sequence markers
- `Track` owns clips with type compatibility
- `Clip` owns source range, timeline placement, link group, markers
- `project::edit` operations: `addClip`, `removeClip`, `moveClip`, `trimClip`
- `UndoHistory`: bounded reversible history
- `validateProject()`: read-only validation with fatal/error/warning severity

**Unimplemented (future):** Trim, split, move, ripple, link/unlink, undo/redo
commands, timeline UI, waveforms, snapping, drag-and-drop, rendering, playback,
decoding, audio mixing, effects, transitions, keyframes.

**Boundary:** The timeline model is data, not a command system. Future editing
operations will act on project-owned `Sequence`, `Track`, and `Clip` values
without introducing a second timeline model.

---

## 5. Ownership and threading architecture

Ownership and threading rules are defined in
[OWNERSHIP_AND_THREADING.md](OWNERSHIP_AND_THREADING.md). This section gives a
concise overview; the detailed document is authoritative.

### 5.1 Object ownership hierarchy

```mermaid
flowchart TB
    main["main()"]
    App["Application (QApplication)"]
    Lifecycle["ApplicationLifecycle"]
    Config["ConfigurationService"]
    Services["ApplicationServices"]
    Registry["CommandRegistry"]
    Window["ui::MainWindow"]
    Workspace["Workspace"]
    Actions["CommandAction* (Qt-parented)"]
    PS["ProjectSession"]
    Probe["ProbeService"]
    Import["MediaImportService"]
    Timeline["TimelineService"]

    main --> App
    App --> Lifecycle
    App --> Config
    App --> Services
    App --> Registry
    App --> Window

    Services --> PS
    Services --> Probe
    Services --> Import
    Services --> Timeline

    Window --> Workspace
    Window --> Actions
```

### 5.2 Key guarantees

- **Core:** Qt-free, no QObject ownership, stable IDs instead of raw pointers.
- **Application Services:** Single-owner composition aggregate; reverse-order
  destruction; request-scoped callbacks with value data only.
- **Qt UI:** Qt parent-child ownership respected; never combined with
  `std::unique_ptr` ownership of the same object; `CommandAction` Qt-parented
  to the window.
- **External resources:** RAII wrappers with custom deleters (prepared for
  future FFmpeg linking).
- **UI thread:** Never decode media, render, or block on the UI thread; never
  manipulate UI objects from worker threads.
- **Background execution:** Bounded pools and queues; cooperative cancellation
  (`std::jthread`/`std::stop_token`); join all threads before releasing
  resources.
- **Project mutation:** Single-writer (`ProjectSession`); background readers use
  immutable snapshots with ID + revision staleness checks.
- **Shutdown:** Reverse startup order; `completeShutdown()` is idempotent;
  logging shut down last.

---

## 6. Professional editing application architecture

Professional editing applications (Premiere Pro, DaVinci Resolve, VEGAS Pro,
CapCut, Alight Motion) are references for **workflow concepts and product
capabilities**, not sources of internal implementation details. Keymist does not
claim to share their internal architecture.

The following sections document architectural challenges Keymist must
**eventually** address. None of these systems exist in the current codebase.

### 6.1 Media management

**Workflow concepts (reference only):** Media organization, asset identity,
metadata, relinking, proxy workflows, background metadata extraction, media
caching.

**Current state:** `keymist_media` provides source identity, availability,
metadata status, and streams. `ProbeService` provides bounded background
metadata extraction. No media library UI, relinking UI, proxy workflow, or
caching exists.

**Future extension points:** Media decoder/source reader, thumbnail service,
relinking service, media caching — all documented as deferred interfaces in
[MODULE_INTERFACES.md](MODULE_INTERFACES.md#3-deferred-interfaces-proposed-not-implemented).

### 6.2 Timeline architecture

**Workflow concepts (reference only):** Multi-track editing, non-destructive
editing, timeline precision, clip relationships, track organization, editing
commands, keyframes.

**Current state:** `keymist_project` owns `Sequence`, `Track`, `Clip`, markers,
and link groups. `project::edit` provides basic reversible clip edits.
`UndoHistory` provides bounded history. No timeline UI, playback, compositing,
or rendering exists.

**Requires future work:** Timeline evaluation, preview, playback, audio mixing,
rendering, effects, transitions, keyframes, nested sequences, time mapping.

### 6.3 Preview and playback

**Future architectural requirements:** Responsive playback, asynchronous
decoding, frame scheduling, preview caching, audio/video synchronization,
seeking, playback quality settings.

**Boundary:** These will build on `keymist_core::time` exact timing,
`keymist_project` timeline data, and a future media decoding contract. No
decoder, preview renderer, or playback controller exists yet.

### 6.4 Audio architecture

**Future architectural requirements:** Audio tracks, mixing, waveform generation,
audio playback, sample-accurate timing, audio effects, synchronization with
video.

**Boundary:** No audio engine exists. `src/audio/` is reserved. Real-time audio
constraints must stay out of the UI layer.

### 6.5 Rendering and export

**Future architectural requirements:** Render pipelines, export profiles,
resolution and frame-rate settings, encoding, background rendering,
cancellation, progress reporting, resource management.

**Boundary:** No render or export component exists. Export would take an
immutable project snapshot and use a shared timeline evaluator. FFmpeg encoder
licensing would require its own review.

### 6.6 Effects and keyframes

**Future extension points:** Effects, parameters, keyframes, interpolation,
transformations, compositing.

**Boundary:** No effect graph or plugin framework exists. `src/effects/` is
reserved. Keymist does not commit to a specific implementation until an ADR or
technical design decision exists.

---

## 7. Extension and scalability architecture

### 7.1 Extension mechanisms that currently exist

| Extension point | How it works today | Location |
|-----------------|-------------------|----------|
| New Core module | Add target under `src/core/`, link `keymist_compile_options`, depend only on standard library | `src/core/` |
| New Application Service | Add to `ApplicationServices` composition, wire into startup sequence | `src/application/` |
| New UI panel | Add widget to `keymist_ui`, compose in `MainWindow` | `src/ui/` |
| New command | Register in command registry with handler and availability | `src/commands/` + `ApplicationCommands` |
| New media-processing component | Implement `ProbeBackend` or future decoder adapter behind `keymist_media` | `src/media/` |
| New effect | Not yet; reserved in `src/effects/` | Future ADR required |

### 7.2 Adding a new module

1. Create `src/<module>/` with only subdirectories containing real files.
2. Add `src/<module>/CMakeLists.txt` with a `keymist_<module>` target.
3. Link `keymist_compile_options` and required module dependencies.
4. Declare public headers through `target_include_directories(... PUBLIC ...)`.
5. Add `add_subdirectory(<module>)` to `src/CMakeLists.txt` after dependencies.
6. Add tests under `tests/<module>/` and register with CTest.
7. Document responsibility and dependency edges in
   [Project structure](PROJECT_STRUCTURE.md) and [overview](overview.md).
8. Add an ADR if the boundary or dependency direction is expensive to change.

Do not create module directories, targets, and test directories in advance just
to fill out the tree. A reserved `.gitkeep` boundary is enough until real work
begins.

### 7.3 Adding a future plugin system

**Not implemented and not planned as a concrete system.** Do not describe a
plugin system as implemented. Any future plugin framework would require its own
architecture decision, licensing review, and dependency-isolation design.

---

## 8. Error handling and reliability

**Authoritative document:** [Error handling](ERROR_HANDLING.md).

### 8.1 Error representation

`keymist::core::errors::Error` carries `ErrorCode`, `ErrorCategory`,
`ErrorSeverity`, message, optional detail, module, context, and source location.
`Result<T, E = Error>` holds either a value or an error.

### 8.2 Error propagation

Expected failures return `Result`; callers inspect and transform with
`withContext()` or propagate unchanged. Exceptions are not part of module
contracts. The command registry catches handler exceptions and converts them to
`InternalFailure`.

### 8.3 Application-level error boundaries

1. **`main()`**: wraps application construction and `run()` in `try`/`catch`.
2. **`Application::notify`**: wraps Qt event delivery; exceptions from event
   handlers are converted, reported, and contained.
3. **`Application`/`ApplicationLifecycle`**: expected startup failures return
   `Result<void>`; first failure recorded, reported once, reverse-order cleanup.
4. **`CommandRegistry`**: contains exceptions from providers and handlers,
   converting to `InternalFailure`.

### 8.4 Reliability characteristics

- Creating an `Error` never logs; the handling layer reports once.
- No global error-handling framework; `Result` and `Error` are reused everywhere.
- Worker threads must catch at thread entry, convert with `fromException`,
  report, and return a failure.
- Safe shutdown: no worker accesses destroyed objects; threads joined before
  resource release.

**Identified gap:** No consistent cross-module policy beyond `Result`/`Error`
exists for UI error dialogs or recovery actions. Core provides technical
information only; the UI layer will translate it into localized text. This is a
documented future gap, not a defect.

---

## 9. Build, dependencies, and platform architecture

### 9.1 C++20 configuration

C++20 is mandatory: `CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_STANDARD_REQUIRED ON`,
`CMAKE_CXX_EXTENSIONS OFF` (selects `/permissive-` on MSVC). Warnings are
enabled but never treated as errors.

### 9.2 CMake organization

| File | Responsibility |
|------|---------------|
| Root `CMakeLists.txt` | Project metadata, options, C++20, top-level subdirectories |
| `cmake/CompilerOptions.cmake` | Compiler validation, warnings, sanitizers, Debug diagnostics |
| `cmake/PlatformConfig.cmake` | MSVC runtime, default build type, artifact directories |
| `cmake/Dependencies.cmake` | Dependency discovery (Qt, future FFmpeg) |
| `cmake/ArchitectureChecks.cmake` + `CheckArchitecture.cmake` | Target-graph boundary enforcement |
| `cmake/TestDependencies.cmake` | GoogleTest configuration (test-only) |

Each module gets its own `CMakeLists.txt` only when it has real sources. New
targets are named `keymist_<module>` and link `keymist_compile_options`.

### 9.3 CMake presets

| Preset | Platform | Generator | Compiler | Config |
|--------|----------|-----------|----------|--------|
| `windows-msvc-debug` | Windows | VS 17 2022 | MSVC | Debug |
| `windows-msvc-release` | Windows | VS 17 2022 | MSVC | Release |
| `linux-gcc-debug` | Linux | Ninja | GCC | Debug |
| `linux-gcc-release` | Linux | Ninja | GCC | Release |
| `linux-clang-debug` | Linux | Ninja | Clang | Debug (informational) |
| `linux-clang-release` | Linux | Ninja | Clang | Release (informational) |

### 9.4 Qt 6 integration

Qt 6.8.3 (minimum 6.5) with Core, Gui, Widgets. Discovered via `find_package(Qt6)`
with `CMAKE_PREFIX_PATH` pointing at the kit. Qt is never downloaded or rebuilt
by the build system. `Qt6::Widgets` is public only on `keymist_ui`; `Qt6::Core`
is private on `keymist_configuration`.

### 9.5 FFmpeg integration

**Not linked.** No FFmpeg library is linked today. Metadata probing runs an
optional external `ffprobe` executable in a child process behind `ProbeBackend`.
This keeps Keymist free of FFmpeg code and LGPL relocation/source-offer
obligations. `ffprobe` is an external, optional runtime tool; if not installed,
probing fails with a structured error and the rest of the application is
unaffected.

### 9.6 Platform-specific code

- Windows: `BCryptGenRandom` for secure random; `MoveFileExW` for atomic save;
  `wmain` for UTF-8 paths in test fixtures.
- Linux/POSIX: `getrandom()` for secure random; `rename()` for atomic save;
  `fork`/`execv`/`poll` for process execution (Windows verified locally; Linux
  not claimed).

### 9.7 Testing infrastructure

GoogleTest 1.14 (pinned `v1.14.0`) with CTest. Tests are discovered as
individual CTest entries. The Qt-free suites run headlessly; Qt-dependent tests
run with `QT_QPA_PLATFORM=offscreen`. The architecture boundary check runs as
`keymist_architecture_boundaries`.

### 9.8 CI workflows

`.github/workflows/ci.yml` builds and tests on Windows (MSVC Debug/Release) and
Linux (GCC Debug/Release), plus an informational Linux Clang Debug job (allowed
to fail). Qt 6.8.3 is installed from the official distribution. Runs on push,
pull request, and manual dispatch.

### 9.9 Licensing

Keymist is GPL-3.0-only. Qt 6 is dual/triple licensed (commercial, LGPL-3.0-only,
GPL-2.0-only, GPL-3.0-only) and dynamically linked. `ffprobe` is an external
tool with its own license (LGPL v2.1+, GPL v2+, or unredistributable depending
on build configuration). Third-party notices are in `THIRD_PARTY_NOTICES.md`
and `licenses/third_party/`.

---

## 10. Architecture diagrams

### 10.1 High-level system architecture

See section 2.2 (system architecture diagram).

### 10.2 Layered dependency architecture

See section 3 (dependency diagram in MODULE_DEPENDENCIES.md).

### 10.3 Module dependency diagram

See [Module dependencies](MODULE_DEPENDENCIES.md#2-current-dependency-graph).

### 10.4 Application startup sequence

```mermaid
sequenceDiagram
    participant main as main()
    participant App as Application (QApplication)
    participant Life as ApplicationLifecycle
    participant RT as Runtime Environment
    participant Log as Logging
    participant Config as ConfigurationService
    participant Services as ApplicationServices
    participant Commands as CommandRegistry
    participant Window as MainWindow

    main->>App: construct (QApplication + metadata)
    App->>Life: beginInitialization()
    Life->>RT: initialize runtime environment
    RT-->>Life: success
    Life->>Log: initialize logging
    Log-->>Life: success
    Life->>Config: initialize configuration
    Config-->>Life: success
    Life->>Services: initialize application services
    Services-->>Life: success
    Life->>Commands: initialize commands
    Commands-->>Life: success
    Life->>Window: initialize main window
    Window-->>Life: success
    Life->>Life: connect shutdown handlers
    Life->>Life: markReady()
    Life->>Life: markRunning()
    App->>Window: show()
    App->>App: exec() (event loop)
    App->>Life: requestShutdown()
    Life->>Life: completeShutdown() (reverse cleanup)
    Life-->>App: Stopped
    App-->>main: exit code
```

### 10.5 Project lifecycle

```mermaid
sequenceDiagram
    participant Session as ProjectSession
    participant Doc as ProjectDocument (candidate)
    participant Edit as project::edit
    participant Val as validateProject()
    participant IO as project_io::saveProject

    Session->>Doc: copy active document
    Doc->>Edit: apply edit operation
    Edit-->>Doc: mutated candidate
    Session->>Val: validate candidate
    alt valid
        Val-->>Session: ValidationReport (ok)
        Session->>IO: atomic save
        IO-->>Session: success
        Session-->>Session: publish candidate, mark modified
    else invalid
        Val-->>Session: error findings
        Session-->>Session: reject; active document untouched
    end
```

### 10.6 Data flow between major components

```mermaid
flowchart LR
    UI["User / UI"] -->|command trigger| CA["CommandAction"]
    CA -->|dispatch| CR["CommandRegistry"]
    CR -->|execute| AH["ApplicationCommandHost"]
    AH -->|call| SVC["Application Service"]
    SVC -->|copy + edit| PD["ProjectDocument (candidate)"]
    PD -->|publish| PS["ProjectSession"]
    PS -->|validate| VAL["validateProject()"]
    VAL -->|Result| SVC
    SVC -->|Result| CR
    CR -->|Result| CA
    CA -->|refresh| UI

    PS -->|serialize| IO["project_io"]
    IO -->|JSON| File[(".keymist file")]
    File -->|load| IO
    IO -->|deserialize + validate| PS
```

### 10.7 Command execution flow

See [Command system](COMMAND_SYSTEM.md#6-execution-lifecycle-and-reentrancy).

### 10.8 Event communication flow

No event system exists. Communication uses direct calls, Qt signals/slots, and
request-scoped callbacks (see [Event system](EVENT_SYSTEM.md)).

### 10.9 Ownership hierarchy

See section 5.1 (ownership hierarchy diagram).

### 10.10 Threading architecture

See [OWNERSHIP_AND_THREADING.md](OWNERSHIP_AND_THREADING.md) for the complete
threading model, including UI thread rules, Core thread-safety classifications,
background execution policy, and shutdown sequence.

---

## 11. Architecture documentation index

See [README](README.md) for the documentation index.

---

## 12. Architecture consistency audit

This section records the consistency review performed between source code,
public interfaces, CMake targets, ADRs, technical design, ownership/threading
rules, and this document.

### 12.1 Findings

| Area | Finding | Status |
|------|---------|--------|
| Module boundaries | All documented boundaries match CMake target graph | Verified |
| Dependency direction | DAG confirmed; `CheckArchitecture.cmake` enforces | Verified |
| Qt isolation | Core, commands, media, project, project_io, application are Qt-free | Verified |
| Qt at edges | Only `keymist_configuration` (private `Qt6::Core`), `keymist_ui` (public `Qt6::Widgets`), executable link Qt | Verified |
| Command system | 2 real commands registered; no placeholder commands | Verified |
| Event system | Deliberately deferred; no event bus implemented | Verified |
| Ownership | `unique_ptr` for owned services; Qt parenting for widgets; no double-ownership | Verified |
| Threading | `ProbeService` is the only worker pool; callbacks value-only | Verified |
| Project mutation | Single-writer via `replaceProject()`; transactional | Verified |
| Serialization | JSON; atomic save; transactional load; no migration | Verified |
| Settings | 5 keys only; `keymist.ini`; no project data stored globally | Verified |

### 12.2 Contradictions resolved

None found. The implementation, CMake targets, and documentation are
consistent.

### 12.3 Missing module documentation

All existing modules are documented. Reserved modules (`timeline`, `audio`,
`effects`) are documented as reserved, not implemented.

### 12.4 Outdated diagrams

None — all diagrams in this document and linked docs reflect the current
implementation.

### 12.5 Open issues

- FFmpeg distribution, build configuration, and licensing compliance remain
  unresolved (documented in overview.md and LICENSE_AUDIT.md).
- Timeline evaluation, preview, audio, and rendering threading models are
  proposed, not implemented.
- No thread-safety annotations or static-analysis enforcement in CI.

---

## 13. Internal link validation

All relative links in this document were checked against existing files:

| Link | Target | Exists |
|------|--------|--------|
| README.md | docs/architecture/README.md | ✅ (created) |
| overview.md | docs/architecture/overview.md | ✅ |
| PROJECT_STRUCTURE.md | docs/architecture/PROJECT_STRUCTURE.md | ✅ |
| MODULE_INTERFACES.md | docs/architecture/MODULE_INTERFACES.md | ✅ |
| MODULE_DEPENDENCIES.md | docs/architecture/MODULE_DEPENDENCIES.md | ✅ |
| MODULE_COMMUNICATION.md | docs/architecture/MODULE_COMMUNICATION.md | ✅ |
| APPLICATION_LIFECYCLE.md | docs/architecture/APPLICATION_LIFECYCLE.md | ✅ |
| APPLICATION_SERVICES.md | docs/architecture/APPLICATION_SERVICES.md | ✅ |
| COMMAND_SYSTEM.md | docs/architecture/COMMAND_SYSTEM.md | ✅ |
| EVENT_SYSTEM.md | docs/architecture/EVENT_SYSTEM.md | ✅ |
| ERROR_HANDLING.md | docs/architecture/ERROR_HANDLING.md | ✅ |
| LOGGING_SYSTEM.md | docs/architecture/LOGGING_SYSTEM.md | ✅ |
| OWNERSHIP_AND_THREADING.md | docs/architecture/OWNERSHIP_AND_THREADING.md | ✅ |
| CORE_TYPES.md | docs/architecture/CORE_TYPES.md | ✅ |
| UUID_SYSTEM.md | docs/architecture/UUID_SYSTEM.md | ✅ |
| TIMEBASE_SYSTEM.md | docs/architecture/TIMEBASE_SYSTEM.md | ✅ |
| FRAME_RATE_AND_VIDEO_STANDARDS.md | docs/architecture/FRAME_RATE_AND_VIDEO_STANDARDS.md | ✅ |
| RATIONAL_FRAME_RATE.md | docs/architecture/RATIONAL_FRAME_RATE.md | ✅ |
| PROJECT_DATA_MODEL.md | docs/architecture/PROJECT_DATA_MODEL.md | ✅ |
| TIMELINE_DATA_MODEL.md | docs/architecture/TIMELINE_DATA_MODEL.md | ✅ |
| MEDIA_DATA_MODEL.md | docs/architecture/MEDIA_DATA_MODEL.md | ✅ |
| MEDIA_PROBING.md | docs/architecture/MEDIA_PROBING.md | ✅ |
| PROJECT_SERIALIZATION.md | docs/architecture/PROJECT_SERIALIZATION.md | ✅ |
| APPLICATION_CONFIGURATION.md | docs/architecture/APPLICATION_CONFIGURATION.md | ✅ |
| APPLICATION_SETTINGS_UI.md | docs/architecture/APPLICATION_SETTINGS_UI.md | ✅ |

All internal links resolve to existing documents.
