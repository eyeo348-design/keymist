# Module dependencies

This document is the dependency model for the Keymist targets that exist today
and the allowed direction for the reserved modules. It is derived from the
actual CMake target graph, not from desired future structure. The automated
check is the CTest entry `keymist_architecture_boundaries`, produced by
`cmake/ArchitectureChecks.cmake` and evaluated by `cmake/CheckArchitecture.cmake`.

Related documents:

- [Module interfaces](MODULE_INTERFACES.md) — public contracts, ownership, and
  deferred interfaces.
- [Module communication](MODULE_COMMUNICATION.md) — call, value, async, error,
  and cancellation flows.
- [Architecture overview](overview.md) and
  [Project structure](PROJECT_STRUCTURE.md).

## 1. Current CMake targets and direct dependencies

`PUBLIC` means the dependency is part of the target's compile and link
interface. `PRIVATE` means it is used only to build the target and is not
exposed to its consumers.

| Target | Kind | Direct dependencies | Why the edge exists |
| --- | --- | --- | --- |
| `keymist_core` | Static library | `PUBLIC keymist_compile_options`, `Threads::Threads`; `PRIVATE bcrypt` on Windows | Application-independent foundations: error/result types, logging, IDs, exact time and video values, UUID generation. `Threads::Threads` is required for the thread-safe logger and platform random sources; `bcrypt` is a private Windows CSPRNG implementation detail. No Keymist module dependency. |
| `keymist_commands` | Static library | `PUBLIC keymist_core`, `keymist_compile_options` | Command IDs, metadata, contexts, availability, registry, and shortcuts use Core errors, logging, and value types. Qt-independent. |
| `keymist_media` | Static library | `PUBLIC keymist_core`, `keymist_compile_options`, `Threads::Threads` | Media source/catalog/metadata model and bounded probing service. Probing owns worker threads, so `Threads::Threads` is required. It never depends on project, project I/O, application, commands, UI, or Qt. |
| `keymist_project` | Static library | `PUBLIC keymist_core`, `keymist_media`, `keymist_compile_options` | Project document, sequences, tracks, clips, media assets, validation, and `project::edit` operations. It depends on `keymist_media` because a project media asset references a `MediaSource` by identity and the project validates that reference. It does not depend on project I/O, application, UI, or Qt. |
| `keymist_project_io` | Static library | `PUBLIC keymist_core`, `keymist_media`, `keymist_project`, `keymist_compile_options` | JSON serialization, transactional loading, version checks, path resolution, and atomic save of `ProjectDocument` values. It is the persistence boundary around the domain; it never probes, decodes, or opens media. |
| `keymist_application` | Static library | `PUBLIC keymist_compile_options`, `keymist_core`, `keymist_media`, `keymist_project`, `keymist_project_io` | Qt-independent use cases: `ProjectSession`, `MediaImportService`, `TimelineService`, `EditOperations`, `UndoHistory`, `ApplicationServices`, and the settings contract (`ApplicationSettingsGateway`, `SettingsDraft`). Public headers expose types from all four Keymist dependencies, so those edges are `PUBLIC`. No dependency on commands, configuration, UI, or Qt. |
| `keymist_lifecycle` | Static library | `PUBLIC keymist_commands`, `keymist_core`, `keymist_compile_options` | Qt-independent application state machine, startup/cleanup order, and application command definitions/host interface. It registers commands, so it depends on `keymist_commands`; it uses Core for results and metadata. |
| `keymist_configuration` | Static library | `PUBLIC keymist_application`, `keymist_core`, `keymist_compile_options`; `PRIVATE Qt6::Core` | Infrastructure adapter implementing `application::ApplicationSettingsGateway` over `QSettings`. `Qt6::Core` is private so public headers and the compile interface expose no Qt types. It is built only when `KEYMIST_BUILD_APP=ON`. |
| `keymist_ui` | Static library | `PUBLIC keymist_commands`, `keymist_compile_options`, `Qt6::Widgets`; `PRIVATE keymist_application`, `keymist_core` | Qt Widgets presentation layer: `MainWindow`, `SettingsDialog`, and the registry-backed `CommandAction`. `Qt6::Widgets` is public because public UI headers derive from Qt widget types. It sees only the Qt-free settings contract from `keymist_application`, never `keymist_configuration` or `QSettings`. |
| `keymist` | Executable | `PRIVATE keymist_application`, `keymist_configuration`, `keymist_lifecycle`, `keymist_core`, `keymist_ui`, `keymist_compile_options`, `Qt6::Widgets` | Composition root. It creates the lifecycle, application services, configuration adapter, command registry, and main window. It is the only target that combines Qt Widgets with the persistence adapter. |
| `keymist_cpp20_check` | Executable | `keymist_compile_options` | Compiler/toolchain check only; no production module dependency. |

Test executables (`tests/*`) link the production targets under test and
GoogleTest. Test code is never linked into production targets. The
`tests/app/configuration` tests are the only test target that requires Qt
(`Qt6::Core`), because they exercise the Qt Core adapter.

## 2. Current dependency graph

```mermaid
flowchart TB
    app["keymist (executable)"]
    lifecycle["keymist_lifecycle"]
    configuration["keymist_configuration"]
    ui["keymist_ui"]
    application["keymist_application"]
    projectio["keymist_project_io"]
    project["keymist_project"]
    commands["keymist_commands"]
    media["keymist_media"]
    core["keymist_core"]

    app --> ui
    app --> configuration
    app --> lifecycle
    app --> application
    app --> core
    lifecycle --> commands
    lifecycle --> core
    configuration --> application
    configuration --> core
    configuration -. "Qt6::Core (private)" .-> qtcore["Qt 6 Core"]
    ui --> commands
    ui --> application
    ui --> core
    ui --> qtwidgets["Qt6::Widgets"]
    application --> projectio
    application --> project
    application --> media
    application --> core
    projectio --> project
    projectio --> media
    projectio --> core
    project --> media
    project --> core
    media --> core
    commands --> core
```

The diagram shows the current forward edges only. Every target is acyclic; no
module depends on a layer above it.

## 3. Allowed and forbidden dependencies

| Module | May depend on | Must not depend on |
| --- | --- | --- |
| `keymist_core` | C++ standard library, platform/thread support | Any `keymist_*` module, Qt, FFmpeg, filesystem persistence, project/UI concepts |
| `keymist_commands` | `keymist_core` | Qt, UI, project, media, application, lifecycle |
| `keymist_media` | `keymist_core` | Qt, project, project I/O, application, commands, UI, timeline, audio, effects |
| `keymist_project` | `keymist_core`, `keymist_media` | Qt, project I/O (JSON/filesystem), application, commands, UI, media decoding/probing implementations |
| `keymist_project_io` | `keymist_core`, `keymist_media`, `keymist_project` | Qt, application, commands, UI, media probing/decoding |
| `keymist_application` | `keymist_core`, `keymist_media`, `keymist_project`, `keymist_project_io` | Qt, UI, configuration, commands, lifecycle (application commands are composed in `keymist_lifecycle`/the executable) |
| `keymist_lifecycle` | `keymist_core`, `keymist_commands` | Qt, UI, configuration, project, media, project I/O, application |
| `keymist_configuration` | `keymist_application`, `keymist_core`, `Qt6::Core` (private) | UI, commands, project, media, lifecycle; public Qt types |
| `keymist_ui` | `keymist_commands`, `keymist_application` (Qt-free contracts), `keymist_core`, `Qt6::Widgets` | `keymist_configuration`, `QSettings`, project mutation/domain logic, media decoding/rendering, lifecycle |
| `keymist` executable | All modules, `Qt6::Widgets` | Domain algorithms, JSON parsing, media decoding, or timeline rules implemented directly in the executable |

Reserved source directories (`src/timeline`, `src/audio`, `src/effects`) do not
have CMake targets yet. Their intended direction is:

- `keymist_timeline` (if introduced) may depend on `keymist_project` and
  `keymist_core`, but must not introduce a second sequence/track/clip model.
  Today the timeline data model lives in `keymist_project`, and the approved
  clip edit operations live in `keymist_project::edit`, so no separate target is
  justified yet.
- `keymist_audio` may depend on `keymist_core` (and later a media decoding
  contract owned by `keymist_media`), never on UI or project mutation.
- `keymist_effects` may depend on `keymist_core` and narrow value/processing
  contracts; it must not depend on UI, project persistence, or concrete FFmpeg
  types.

## 4. Cross-cutting rules

1. **No cycles.** If two modules need each other, the shared value or contract
   moves to Core or a narrow interface owned by one side. The current graph is a
   DAG; `CheckArchitecture.cmake` pins each target's allowed edges.
2. **Core is Qt-free and domain-neutral.** Qt message-handler integration lives
   in `src/app/logging`; settings persistence lives in
   `keymist_configuration`; text layout for future rasterization belongs in a
   Qt adapter, not in Core.
3. **Qt stays at the edges.** Only `keymist_configuration` (private
   `Qt6::Core`), `keymist_ui` (public `Qt6::Widgets`), and the `keymist`
   executable may link Qt. `Qt6::Widgets` is never exposed outside the
   presentation layer and executable.
4. **Persistence is a boundary, not a domain concern.** `project` has no JSON or
   filesystem dependency; `project_io` constructs and validates domain values;
   `application::ProjectSession` owns the file path and save/open lifecycle.
5. **Services receive dependencies explicitly.** Constructors take references or
   owning `std::unique_ptr`s. There is no global service locator, dependency
   injection framework, or singleton state. `ProjectSession` is the single
   owner of mutable active project state; services borrow it for documented
   owning-thread operations and never retain stale pointers across calls.
6. **UI calls application/command boundaries.** UI widgets do not mutate
   `ProjectDocument`, `Sequence`, `Track`, or `Clip` directly. Editing goes
   through the approved application edit path or an application service.
7. **No FFmpeg leakage.** No FFmpeg library is linked today. Metadata probing
   runs an optional external `ffprobe` process behind `ProbeBackend`. If
   decoding/rendering is added later, third-party headers must stay inside
   `keymist_media` or a backend adapter and must respect the licensing rules in
   `docs/development/LICENSING_POLICY.md`.
8. **Test-only dependencies stay in tests.** GoogleTest is configured only by
   `tests/CMakeLists.txt` and is never linked into production targets.

## 5. Enforcement and gaps

`CheckArchitecture.cmake` already enforces:

- the set of required Qt-free production targets and their allowed Keymist
  edges;
- that `keymist_configuration` links `Qt6::Core` privately and exposes no Qt
  compile interface;
- that `keymist_ui` is the only library exposing `Qt6::Widgets`;
- that the executable links presentation/configuration/lifecycle as the
  composition root and exposes no compile-time Qt dependency.

No additional target or architecture check was needed for the edit operations
work: `project::edit` lives in the existing `keymist_project` target, and
`EditOperations`/`UndoHistory` live in the existing `keymist_application`
target, so the dependency graph gains no new edges. The architecture check's
manifest automatically covers the same targets.

Known deliberate limitations, documented rather than hidden:

- `keymist_application` still exposes `keymist_project`, `keymist_media`, and
  `keymist_project_io` types in its public headers, so those dependencies are
  `PUBLIC`. Narrowing them later would require pimpl/value-erasure changes that
  are not justified by current usage.
- The `keymist_lifecycle` target owns only application-level commands (settings,
  exit). Timeline edit commands and undo/redo command definitions do not exist
  yet; when they are added, their handlers should call the application
  `EditOperations`/`UndoHistory` paths through explicit references wired at the
  composition root, not through a new global registry or event bus.
