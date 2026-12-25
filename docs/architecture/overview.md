# Architecture overview

Keymist is a C++20 desktop application built with Qt 6 Widgets and CMake. This
document describes the intended module boundaries for version 0.1.x and
beyond. Today the repository contains the application shell and lifecycle, the
Qt Widgets main window and application settings dialog, the application
configuration infrastructure adapter, the Qt-independent command system and its
application commands, the `keymist_core` logging, error-handling, core-type,
UUID, timebase, and frame-rate/video-standards foundations, the Qt-independent
in-memory `keymist_project` domain model with its timeline data model, the
Qt-independent `keymist_project_io` project-file library, the Qt-independent
`keymist_media` source and metadata model with its probing service, the
Qt-independent application layer for project sessions, media import,
sequence-level timeline coordination, and application settings contracts, and
the toolchain and target-graph architecture checks; the design will be refined
through architecture decision records as modules are implemented.

The physical directory layout, header conventions, and dependency rules are in
[Project structure](PROJECT_STRUCTURE.md). The repository-wide boundary
contracts are documented in [Module interfaces](MODULE_INTERFACES.md),
[Module dependencies](MODULE_DEPENDENCIES.md), and
[Module communication](MODULE_COMMUNICATION.md).

## Guiding principles

- **Explicit boundaries.** Editing logic must not depend on widgets, and media
  decoding must not depend on the timeline.
- **Small, focused targets.** Each module becomes its own CMake target with a
  narrow public header surface.
- **Portability first.** Windows and Linux are equally supported; platform
  specifics are isolated behind interfaces.
- **No premature abstraction.** Modules are added when they have real work to
  do, not to fill out the directory tree.

## Planned modules

| Directory | Responsibility |
| --- | --- |
| `src/app` | Composition root: application entry point, application startup, wiring, and global lifecycle. The state machine, startup order, shutdown, and exit codes are described in [Application lifecycle](APPLICATION_LIFECYCLE.md). The Qt Core configuration adapter (`ConfigurationService`, the only `QSettings` user), application metadata and paths, and the executable live here. Application settings contracts, editable drafts, and their persistence boundary are described in [Application configuration](APPLICATION_CONFIGURATION.md). Application command registration and host callbacks live here; command definitions stay Qt-independent in `keymist_lifecycle`. |
| `src/commands` | Qt-independent command system: strongly typed IDs, metadata, contexts, dynamic availability, structured execution errors, registry, structured shortcuts, overrides, and canonical shortcut text. It has no Qt dependency and is adapted to Qt actions only in `src/ui`. See [Command system](COMMAND_SYSTEM.md). |
| `src/core` | Shared foundations. The thread-safe logging system, centralized error handling, Qt-independent core value types, the RFC 9562 UUID system, the exact timebase system, and the frame-rate/video-standards system are implemented. Core stays independent of Qt; application preferences live in `src/app`, not here. See [Logging system](LOGGING_SYSTEM.md), [Error handling](ERROR_HANDLING.md), [Core types](CORE_TYPES.md), [UUID system](UUID_SYSTEM.md), [Timebase system](TIMEBASE_SYSTEM.md), and [Frame rate and video standards](FRAME_RATE_AND_VIDEO_STANDARDS.md). |
| `src/media` | Qt-independent media source and technical metadata model: stable source identity, availability, metadata status, formats, codecs, streams, video/audio/image metadata, and validation. A Qt-free probing service inspects container and stream headers through an optional external `ffprobe` executable and normalizes the result. It does not decode, play, render, or serialize. See [Media data model](MEDIA_DATA_MODEL.md) and [Media probing](MEDIA_PROBING.md). |
| `src/project` | In-memory project domain model: identity, metadata, settings, sequences, tracks, clips, timeline placement, markers, link groups, media assets, bins, validation, and the `project::edit` clip edit operations (`addClip`, `removeClip`, `moveClip`, `trimClip`) returning reversible operations. Qt-free and filesystem-free. Project media assets reference `keymist_media` sources by identity. See [Project data model](PROJECT_DATA_MODEL.md) and [Timeline data model](TIMELINE_DATA_MODEL.md). |
| `src/project_io` | Project-file persistence: strict JSON schema, deterministic writer, transactional loader, version checks, resource limits, media path resolution, and atomic save. Constructs and validates `keymist_project` values and never touches media. See [Project serialization](PROJECT_SERIALIZATION.md). |
| `src/application` | Qt-independent application layer: one active `ProjectSession` with project create/open/save/save-as/close, unsaved-change protection, and transactional replacement; two-phase media import over the probe service; sequence add/remove timeline coordination; session-bound `EditOperations` and bounded `UndoHistory` for clip editing; explicit dependency-owned `ApplicationServices` composition; and the settings contract (`ApplicationSettingsGateway`, `ApplicationSettingsValues`) with the editable `SettingsDraft` workflow. It owns no domain model, JSON, media decoding, process execution, or Qt code. See [Application services](APPLICATION_SERVICES.md), [Application configuration](APPLICATION_CONFIGURATION.md), and [Module interfaces](MODULE_INTERFACES.md). |
| `src/timeline` | Reserved for future timeline time mapping and evaluation layered on the project-owned timeline data. Basic clip edit operations and undo/redo already live in `keymist_project::edit` and `keymist_application` (see [ADR 0002](../decisions/0002-timeline-edit-command-undo-boundaries.md)); no separate timeline data model is introduced here. |
| `src/effects` | Effect definitions, parameters, and processing graph. |
| `src/audio` | Audio mixing, sample conversion, and monitoring. |
| `src/ui` | Qt Widgets presentation layer and future Qt item-model adapters; currently the `keymist_ui` main window, the registry-backed `CommandAction` adapter, and the application settings dialog. Widgets present state, receive input, translate actions into commands or Qt-free application contracts, and display results/errors. `SettingsDialog` depends on `ApplicationSettingsGateway` and `SettingsDraft`, never on `QSettings` or the concrete configuration adapter; `keymist_ui` does not link `keymist_configuration`. Actions derive metadata, shortcuts, availability, and check state from the command registry and only dispatch through it. See [Application settings UI](APPLICATION_SETTINGS_UI.md) and [Command system](COMMAND_SYSTEM.md). |

## Intended dependency direction

```text
app           -> application, configuration, lifecycle, ui, project_io, project, media, timeline, audio, effects, commands, core
ui            -> commands, application, core, Qt6::Widgets (and later model modules through public headers)
application   -> project_io, project, media, core
configuration -> application, core, Qt6::Core (private)
commands      -> core
project_io    -> project, media, core
project       -> media, core
media         -> core
timeline      -> project, core
audio         -> core
effects       -> core
core          -> C++ standard library only
```

- `core` has no dependencies on other Keymist modules and does not depend on Qt
  or the UI.
- `media` owns all media inspection so the rest of the codebase is shielded from
  tool-specific behavior and version differences. It does not link any FFmpeg
  library: metadata probing runs the optional external `ffprobe` executable in a
  child process behind the `ProbeBackend` interface. Decoding and playback
  remain future work and would require their own licensing and architecture
  review.
- `project` depends on `media` for source identity and availability, and on
  `core` for shared value types. `media` never depends on `project`. The domain
  stays free of JSON and filesystem code.
- `project_io` owns project persistence and depends on `project`, `media`, and
  `core`. It is a boundary around the domain; no domain module depends on it.
  Saving and loading construct and validate ordinary domain values.
- `application` owns session-level coordination and the Qt-free settings
  contract (`ApplicationSettingsGateway`, `ApplicationSettingsValues`) and
  editable `SettingsDraft` workflow. It depends on `project_io`, `project`,
  `media`, and `core`; no domain or infrastructure module depends on it, and it
  has no Qt or `commands` dependency. `ApplicationServices` composes
  `ProjectSession`, `ProbeService`, `MediaImportService`, and `TimelineService`
  by explicit value ownership in dependency order, so borrowing services are
  destroyed before the session and the probe service joins its workers before
  the session is released. Command handlers that invoke services are wired at
  the composition root with explicit references. See
  [Application services](APPLICATION_SERVICES.md) and
  [Application configuration](APPLICATION_CONFIGURATION.md).
- Timeline placement, tracks, clips, markers, link groups, gaps, and duration are
  owned by `project`; basic reversible clip edits (`addClip`, `removeClip`,
  `moveClip`, `trimClip`) also live there in `project::edit`, while
  session-bound execution and undo/redo history live in `application`. A future
  `timeline` module, if introduced, would hold time mapping and evaluation over
  the same project model; it will not create a second sequence/track/clip model.
  See [ADR 0002](../decisions/0002-timeline-edit-command-undo-boundaries.md).
- `timeline`, `effects`, and `audio` operate on data models, not widgets.
- `commands` is Qt-independent and depends only on `core`. It owns command
  identity, metadata, contexts, availability, execution validation, and
  structured shortcuts. The UI adapts commands through `CommandAction`; it does
  not implement command behavior or a second shortcut system.
- `configuration` is an infrastructure adapter over `QSettings` that implements
  `application::ApplicationSettingsGateway`. It may depend on `application` and
  `core`, and links `Qt6::Core` privately so its public headers expose no Qt
  types. Raw key strings and all `QSettings` usage stay inside
  `ConfigurationService.cpp`; `SettingsDraft` belongs to `application`, and the
  compatibility header in `src/app/configuration/` is only an alias.
- `ui` is the presentation layer. It may depend on `commands`, `application`
  (for Qt-free contracts and workflow models such as `ApplicationSettingsGateway`
  and `SettingsDraft`), `core`, and, later, on model modules through their public
  headers. `Qt6::Widgets` is exposed only by `ui` and linked by the executable;
  `ui` does not depend on `configuration`. Model modules, `commands`,
  `application`, and `configuration` never depend on `ui`.
- `app` links the modules together and contains no domain logic. No module
  depends on `app`. It is the only place that combines Qt Widgets with the
  persistence adapter and application services.
- The application layer owns lifecycle orchestration. `keymist_lifecycle` is
  Qt-independent so startup and shutdown behavior can be tested without a GUI;
  the Qt application object and window remain in `app` and `ui`.
- Background probing stays Qt-free in `ProbeService` /
  `MediaImportService::prepareImportAsync()`; worker callbacks handle value
  data only, and a presentation adapter that later observes async work must
  marshal results back to the GUI thread and check widget lifetime before
  updating views.
- The target graph is verified automatically by CTest entry
  `keymist_architecture_boundaries`, generated from CMake target properties by
  `cmake/ArchitectureChecks.cmake` and checked by
  `cmake/CheckArchitecture.cmake`. It rejects Qt links on non-presentation
  targets, public Qt dependencies on `keymist_configuration`, and disallowed
  Keymist edges without scanning source text.

The exact direction of dependencies between timeline, effects, and audio will
be settled when those modules are designed; the diagram is a starting point,
not a commitment. The detailed rules are in
[Project structure](PROJECT_STRUCTURE.md#5-dependency-direction).

## Threading and rendering (not yet designed)

Decoding, playback, and export will need a clear separation between the user
interface thread and worker threads. The threading model, frame formats, color
handling, and rendering approach are deliberately left open; the media and
timeline data models define persistent data, not rendering or playback. The
project model itself is a single-owner value with no internal locking;
concurrent reads are safe only while no thread is mutating it. Background media
analysis copies its inputs, works off-thread,
and returns values to the owning thread. The probe service provides the bounded
worker pool, per-file timeout, cancellation, and progress reporting described in
[Media probing](MEDIA_PROBING.md); it never mutates a project or catalog.
Application services are single-owner values: media-import preparation may run
on a probe worker and callback with prepared value data only, while commit into
the active project happens on the owning thread. See
[Application services](APPLICATION_SERVICES.md).

## Open architectural questions

- Which FFmpeg distribution and build configuration satisfies the project's
  licensing and platform requirements?
- When do effects, keyframes, nested sequences, and audio routing need a project
  format minor or major version bump?
- What is the minimum Qt platform integration needed for GPU-accelerated
  preview?
- How are effects versioned so existing projects survive updates?
