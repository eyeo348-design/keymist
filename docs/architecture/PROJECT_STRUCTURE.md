# Project structure

This document defines the physical layout, module boundaries, and naming
conventions for Keymist. It is the reference for where new code, resources,
tests, tools, and documentation belong.

The structure is intentionally small. Version 0.1.0 contains the application
shell and lifecycle, a minimal Qt Widgets window, the Qt-independent
`keymist_commands` registry and structured shortcut system, the `keymist_core`
logging, error-handling, core-type, UUID, timebase, and
frame-rate/video-standards foundations, the in-memory `keymist_project` domain
model with its timeline data model, the `keymist_project_io` JSON project-file
library, the `keymist_media` metadata and probing model, the Qt-independent
application services layer (`keymist_application`), and the toolchain
check. Basic reversible clip editing operations live in `project::edit`, with
session-bound execution and undo/redo history in `keymist_application`. The
remaining module directories are reserved boundaries, not empty libraries.
Media decoding, playback, rendering, and export are still future work.
Nested `include/` and `src/` directories are created when a module receives its
first real implementation file.

For the high-level module design, see
[Architecture overview](overview.md). For the cross-module contracts, see
[Module interfaces](MODULE_INTERFACES.md),
[Module dependencies](MODULE_DEPENDENCIES.md), and
[Module communication](MODULE_COMMUNICATION.md). For build commands, see
[Building from source](../development/building.md) and the
[CMake build system](../development/CMAKE_SETUP.md).

## 1. Current physical layout

```text
Keymist/
├── CMakeLists.txt
├── CMakePresets.json
├── README.md
├── LICENSE
├── CONTRIBUTING.md
├── .clang-format
├── .editorconfig
├── .gitattributes
├── .gitignore
│
├── cmake/
│   ├── ArchitectureChecks.cmake
│   ├── CheckArchitecture.cmake
│   ├── CompilerOptions.cmake
│   ├── PlatformConfig.cmake
│   └── Dependencies.cmake
│
├── src/
│   ├── CMakeLists.txt
│   ├── app/
│   │   ├── CMakeLists.txt
│   │   ├── main.cpp
│   │   ├── application/
│   │   │   ├── Application.h
│   │   │   ├── Application.cpp
│   │   │   ├── ApplicationCommands.h
│   │   │   ├── ApplicationCommands.cpp
│   │   │   ├── ApplicationExitCode.h
│   │   │   ├── ApplicationLifecycle.h
│   │   │   ├── ApplicationLifecycle.cpp
│   │   │   ├── ApplicationMetadata.h
│   │   │   ├── ApplicationMetadata.cpp
│   │   │   ├── ApplicationPaths.h
│   │   │   ├── ApplicationPaths.cpp
│   │   │   └── ApplicationState.h
│   │   ├── configuration/
│   │   │   ├── CMakeLists.txt
│   │   │   ├── ConfigurationService.h
│   │   │   ├── ConfigurationService.cpp
│   │   │   └── SettingsDraft.h
│   │   └── logging/
│   │       ├── QtLogAdapter.h
│   │       └── QtLogAdapter.cpp
│   ├── ui/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── keymist/
│   │   │       └── ui/
│   │   │           ├── CommandAction.h
│   │   │           ├── MainWindow.h
│   │   │           └── SettingsDialog.h
│   │   └── src/
│   │       ├── CommandAction.cpp
│   │       ├── MainWindow.cpp
│   │       └── SettingsDialog.cpp
│   ├── core/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── keymist/
│   │   │       └── core/
│   │   │           ├── errors/
│   │   │           │   ├── Error.h
│   │   │           │   ├── ErrorCategory.h
│   │   │           │   ├── ErrorCode.h
│   │   │           │   ├── ErrorHandler.h
│   │   │           │   └── Result.h
│   │   │           ├── logging/
│   │   │           │   ├── LogConfig.h
│   │   │           │   ├── LogLevel.h
│   │   │           │   ├── LogRecord.h
│   │   │           │   └── Logger.h
│   │   │           ├── time/
│   │   │           │   ├── FrameRate.h
│   │   │           │   ├── SampleRate.h
│   │   │           │   ├── Timebase.h
│   │   │           │   ├── TimeConversion.h
│   │   │           │   └── TimeSystem.h
│   │   │           ├── types/
│   │   │           │   ├── ByteSize.h
│   │   │           │   ├── Color.h
│   │   │           │   ├── Geometry.h
│   │   │           │   ├── Ids.h
│   │   │           │   ├── Rational.h
│   │   │           │   ├── TimeRange.h
│   │   │           │   ├── TimeValue.h
│   │   │           │   ├── Types.h
│   │   │           │   └── Version.h
│   │   │           ├── uuid/
│   │   │           │   ├── Uuid.h
│   │   │           │   └── UuidGenerator.h
│   │   │           └── video/
│   │   │               ├── AspectRatio.h
│   │   │               ├── ScanMode.h
│   │   │               ├── SequenceConfig.h
│   │   │               ├── VideoCapabilities.h
│   │   │               ├── VideoFormat.h
│   │   │               ├── VideoPreset.h
│   │   │               ├── VideoResolution.h
│   │   │               ├── VideoStandards.h
│   │   │               └── VideoSystem.h
│   │   └── src/
│   │       ├── errors/
│   │       │   ├── Error.cpp
│   │       │   └── ErrorHandler.cpp
│   │       ├── logging/
│   │       │   ├── LogConfig.cpp
│   │       │   ├── LogFormatter.h
│   │       │   ├── LogFormatter.cpp
│   │       │   └── Logger.cpp
│   │       ├── time/
│   │       │   ├── FrameRate.cpp
│   │       │   ├── SampleRate.cpp
│   │       │   ├── Timebase.cpp
│   │       │   └── TimeConversion.cpp
│   │       ├── types/
│   │       │   ├── Ids.cpp
│   │       │   ├── Rational.cpp
│   │       │   ├── TimeRange.cpp
│   │       │   ├── TimeValue.cpp
│   │       │   └── Version.cpp
│   │       ├── uuid/
│   │       │   ├── SecureRandom.h
│   │       │   ├── SecureRandomPosix.cpp
│   │       │   ├── SecureRandomWindows.cpp
│   │       │   ├── Uuid.cpp
│   │       │   └── UuidGenerator.cpp
│   │       └── video/
│   │           ├── AspectRatio.cpp
│   │           ├── ScanMode.cpp
│   │           ├── SequenceConfig.cpp
│   │           ├── VideoCapabilities.cpp
│   │           ├── VideoError.h
│   │           ├── VideoFormat.cpp
│   │           ├── VideoPreset.cpp
│   │           ├── VideoResolution.cpp
│   │           └── VideoStandards.cpp
│   ├── commands/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── keymist/
│   │   │       └── commands/
│   │   │           ├── CommandCategory.h
│   │   │           ├── CommandContext.h
│   │   │           ├── CommandId.h
│   │   │           ├── CommandMetadata.h
│   │   │           ├── CommandRegistry.h
│   │   │           └── CommandShortcut.h
│   │   └── src/
│   │       ├── CommandId.cpp
│   │       ├── CommandRegistry.cpp
│   │       └── CommandShortcut.cpp
│   ├── project/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── keymist/
│   │   │       └── project/
│   │   │           ├── Clip.h
│   │   │           ├── Marker.h
│   │   │           ├── MediaAsset.h
│   │   │           ├── MediaBin.h
│   │   │           ├── MediaLibrary.h
│   │   │           ├── ProjectDocument.h
│   │   │           ├── ProjectMetadata.h
│   │   │           ├── ProjectSettings.h
│   │   │           ├── ProjectTypes.h
│   │   │           ├── ProjectValidation.h
│   │   │           ├── Sequence.h
│   │   │           └── Track.h
│   │   └── src/
│   │       ├── Clip.cpp
│   │       ├── Marker.cpp
│   │       ├── MediaAsset.cpp
│   │       ├── MediaBin.cpp
│   │       ├── MediaLibrary.cpp
│   │       ├── ProjectDocument.cpp
│   │       ├── ProjectError.h
│   │       ├── ProjectMetadata.cpp
│   │       ├── ProjectSettings.cpp
│   │       ├── ProjectTypes.cpp
│   │       ├── ProjectValidation.cpp
│   │       ├── Sequence.cpp
│   │       └── Track.cpp
│   ├── project_io/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── keymist/
│   │   │       └── project_io/
│   │   │           └── ProjectFile.h
│   │   └── src/
│   │       ├── JsonValue.h
│   │       ├── JsonValue.cpp
│   │       ├── ProjectFile.cpp
│   │       ├── ProjectIoError.h
│   │       ├── ProjectReader.cpp
│   │       ├── ProjectSchema.h
│   │       ├── ProjectSchema.cpp
│   │       └── ProjectWriter.cpp
│   ├── application/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── keymist/
│   │   │       └── application/
│   │   │           ├── ApplicationServices.h
│   │   │           ├── ApplicationSettings.h
│   │   │           ├── MediaImportService.h
│   │   │           ├── ProjectSession.h
│   │   │           ├── SettingsDraft.h
│   │   │           └── TimelineService.h
│   │   └── src/
│   │       ├── ApplicationError.h
│   │       ├── ApplicationServices.cpp
│   │       ├── MediaImportService.cpp
│   │       ├── ProjectSession.cpp
│   │       ├── SettingsDraft.cpp
│   │       └── TimelineService.cpp
│   ├── media/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── keymist/
│   │   │       └── media/
│   │   │           ├── AudioStreamMetadata.h
│   │   │           ├── ColorMetadata.h
│   │   │           ├── ImageMetadata.h
│   │   │           ├── MediaCatalog.h
│   │   │           ├── MediaFormat.h
│   │   │           ├── MediaLocation.h
│   │   │           ├── MediaSource.h
│   │   │           ├── MediaStream.h
│   │   │           ├── MediaTypes.h
│   │   │           ├── MediaValidation.h
│   │   │           └── VideoStreamMetadata.h
│   │   └── src/
│   │       ├── AudioStreamMetadata.cpp
│   │       ├── ImageMetadata.cpp
│   │       ├── MediaCatalog.cpp
│   │       ├── MediaError.h
│   │       ├── MediaFormat.cpp
│   │       ├── MediaLocation.cpp
│   │       ├── MediaSource.cpp
│   │       ├── MediaStream.cpp
│   │       ├── MediaTypes.cpp
│   │       ├── MediaValidation.cpp
│   │       └── VideoStreamMetadata.cpp
│   ├── timeline/.gitkeep
│   ├── audio/.gitkeep
│   └── effects/.gitkeep
│
├── resources/
│   ├── resources.qrc
│   ├── about.txt
│   ├── icons/.gitkeep
│   ├── images/.gitkeep
│   ├── fonts/.gitkeep
│   ├── themes/.gitkeep
│   └── translations/.gitkeep
│
├── tests/
│   ├── CMakeLists.txt
│   ├── support/
│   │   ├── TemporaryDirectory.h
│   │   └── TestHelpers.h
│   ├── cpp20/
│   │   ├── CMakeLists.txt
│   │   └── cpp20_check.cpp
│   ├── core/
│   │   ├── CMakeLists.txt
│   │   ├── errors/
│   │   │   └── error_test.cpp
│   │   ├── logging/
│   │   │   └── logging_test.cpp
│   │   ├── time/
│   │   │   ├── framerate_test.cpp
│   │   │   ├── samplerate_test.cpp
│   │   │   ├── time_conversion_test.cpp
│   │   │   ├── time_system_test.cpp
│   │   │   └── timebase_test.cpp
│   │   ├── types/
│   │   │   ├── byte_size_test.cpp
│   │   │   ├── color_test.cpp
│   │   │   ├── geometry_test.cpp
│   │   │   ├── ids_test.cpp
│   │   │   ├── rational_test.cpp
│   │   │   ├── time_range_test.cpp
│   │   │   ├── time_value_test.cpp
│   │   │   └── version_test.cpp
│   │   ├── uuid/
│   │   │   ├── uuid_generator_test.cpp
│   │   │   └── uuid_test.cpp
│   │   └── video/
│   │       ├── aspect_ratio_test.cpp
│   │       ├── custom_preset_test.cpp
│   │       ├── framerate_presets_test.cpp
│   │       ├── resolution_presets_test.cpp
│   │       ├── scan_mode_test.cpp
│   │       ├── sequence_config_test.cpp
│   │       ├── video_capabilities_test.cpp
│   │       ├── video_format_test.cpp
│   │       ├── video_profile_test.cpp
│   │       ├── video_resolution_test.cpp
│   │       └── video_system_test.cpp
│   ├── commands/
│   │   ├── CMakeLists.txt
│   │   ├── command_id_test.cpp
│   │   ├── command_registry_test.cpp
│   │   └── command_shortcut_test.cpp
│   ├── media/
│   │   ├── CMakeLists.txt
│   │   ├── MediaTestSupport.h
│   │   ├── media_catalog_test.cpp
│   │   ├── media_source_test.cpp
│   │   ├── media_types_test.cpp
│   │   └── media_validation_test.cpp
│   ├── app/
│   │   ├── CMakeLists.txt
│   │   ├── commands/
│   │   │   ├── application_commands_test.cpp
│   │   │   └── command_action_test.cpp
│   │   ├── configuration/
│   │   │   ├── configuration_test.cpp
│   │   │   └── settings_draft_test.cpp
│   │   └── lifecycle/
│   │       └── lifecycle_test.cpp
│   ├── project/
│   │   ├── CMakeLists.txt
│   │   ├── ProjectTestSupport.h
│   │   ├── media_model_test.cpp
│   │   ├── project_document_test.cpp
│   │   ├── project_metadata_test.cpp
│   │   ├── project_types_test.cpp
│   │   ├── project_validation_test.cpp
│   │   ├── sequence_track_test.cpp
│   │   └── timeline_model_test.cpp
│   ├── project_io/
│   │   ├── CMakeLists.txt
│   │   ├── ProjectIoTestSupport.h
│   │   ├── project_file_test.cpp
│   │   └── project_serialization_test.cpp
│   └── application/
│       ├── CMakeLists.txt
│       ├── ApplicationTestSupport.h
│       ├── application_services_test.cpp
│       ├── application_settings_test.cpp
│       ├── command_integration_test.cpp
│       ├── media_import_service_test.cpp
│       ├── project_session_test.cpp
│       └── timeline_service_test.cpp
│
├── docs/
│   ├── README.md
│   ├── architecture/
│   │   ├── overview.md
│   │   ├── APPLICATION_CONFIGURATION.md
│   │   ├── APPLICATION_LIFECYCLE.md
│   │   ├── APPLICATION_SERVICES.md
│   │   ├── APPLICATION_SETTINGS_UI.md
│   │   ├── COMMAND_SYSTEM.md
│   │   ├── CORE_TYPES.md
│   │   ├── ERROR_HANDLING.md
│   │   ├── FRAME_RATE_AND_VIDEO_STANDARDS.md
│   │   ├── LOGGING_SYSTEM.md
│   │   ├── MEDIA_DATA_MODEL.md
│   │   ├── PROJECT_DATA_MODEL.md
│   │   ├── PROJECT_SERIALIZATION.md
│   │   ├── PROJECT_STRUCTURE.md
│   │   ├── TIMELINE_DATA_MODEL.md
│   │   ├── TIMEBASE_SYSTEM.md
│   │   └── UUID_SYSTEM.md
│   ├── development/
│   ├── decisions/
│   └── user/.gitkeep
│
├── tools/
│   └── development/.gitkeep
│
└── build/                  Generated by CMake; ignored by Git
```

`src/app`, `src/ui`, `src/core`, `src/commands`, `src/media`, `src/project`,
`src/project_io`, and `src/application` contain the production code today. The `.gitkeep` files reserve
the remaining module and resource boundaries without adding empty source files or
meaningless targets.

## 2. Target module layout

When a module receives real implementation code, use this layout:

```text
src/<module>/
├── CMakeLists.txt
├── include/
│   └── keymist/
│       └── <module>/
│           └── <PublicHeader>.h
├── src/
│   ├── <Implementation>.cpp
│   └── <PrivateHeader>.h
└── forms/                  UI module only, when .ui files are introduced
```

Not every module needs every directory. Create `include/`, `src/`, or `forms/`
only when the module has files for it. For example, a header-only utility module
may need only `include/`, and a module with no public API may keep everything
under `src/`.

The target CMake target name is `keymist_<module>`, for example `keymist_core`,
`keymist_media`, or `keymist_ui`. The current `keymist_ui` target follows this
convention.

## 3. Directory responsibilities

| Directory | Responsibility |
| --- | --- |
| `cmake/` | Reusable CMake modules for compiler options, platform configuration, dependency discovery, and target-graph architecture boundary checks. |
| `src/app/` | Application entry point, Qt application object, startup sequence, composition root, and the Qt Core settings infrastructure adapter. |
| `src/ui/` | Qt 6 Widgets presentation layer: main window, panels, dialogs, widgets, forms, UI-specific controllers, and future Qt item-model adapters. It translates user input into commands or Qt-free service contracts and never persists data or owns domain state. |
| `src/core/` | Shared foundations: common types, time and duration abstractions, errors, the logging system, and utilities. |
| `src/commands/` | Qt-independent command system: strongly typed command IDs, metadata, contexts, dynamic availability, structured errors, registry, structured shortcuts, overrides, and canonical shortcut text. Adapted to Qt actions only in `src/ui`. |
| `src/media/` | Media metadata, file identification, importing, source abstractions, and future FFmpeg integration. |
| `src/project/` | In-memory project domain model: metadata, settings, sequences, tracks, clips, timeline placement, markers, link groups, media assets, bins, validation, and basic reversible clip edit operations in `project::edit`. Serialization, loading, saving, import, and relinking are outside this target. |
| `src/project_io/` | Project-file format and filesystem access: strict JSON reader/writer, schema, version checks, media path resolution, transactional load, and atomic save. Depends on `project`, `media`, and `core`; never probes or opens media. |
| `src/application/` | Qt-independent application layer: active `ProjectSession`, project lifecycle and unsaved-change protection, transactional project replacement, two-phase media import and probing coordination, sequence-level timeline operations, session-bound `EditOperations` and bounded `UndoHistory`, explicit `ApplicationServices` composition, and the Qt-free application settings contract and editable draft. Owns no domain model, JSON, media decoding, or Qt code. |
| `src/timeline/` | Reserved for future time mapping and timeline evaluation layered on the project-owned timeline data. Basic clip edits and undo/redo already live in `keymist_project::edit` and `keymist_application`. |
| `src/audio/` | Audio sources, playback, routing, and processing interfaces. |
| `src/effects/` | Effect definitions, parameters, processing interfaces, and future effect implementations. |
| `resources/` | Static application resources: icons, images, fonts, themes, translations, and the Qt resource file. |
| `tests/` | Toolchain checks and future module tests, kept out of production targets. |
| `docs/` | Architecture, development, decision, and user documentation. |
| `tools/development/` | Repository development tooling that is not part of the application build. |
| `build/` | Generated CMake output only. Never committed. |

### `src/app/`

The composition root. It owns process startup, the Qt application object, the
main window, and the event loop. It may link modules together, but it must not
contain media decoding, timeline editing, effects processing, or other domain
logic.

`src/app` builds three targets:

- `keymist_lifecycle` is a Qt-independent static library containing
  `ApplicationState`, `ApplicationLifecycle`, `ApplicationExitCode`,
  `ApplicationMetadata`, and `ApplicationCommands` (command IDs,
  `ApplicationCommandHost`, and real application command registration). It is
  built whenever the application or the tests are enabled, including with
  `KEYMIST_BUILD_APP=OFF`, so lifecycle and application-command tests run
  without Qt. It links `keymist_commands` and `keymist_core`.
- `keymist_configuration` is the Qt Core infrastructure adapter for the
  Qt-free `application::ApplicationSettingsGateway` contract. Its
  `ConfigurationService` owns the INI persistence, validation, migration, and
  recent-project storage; the public headers expose no Qt types, and
  `Qt6::Core` is a private link dependency. The compatibility
  `configuration/SettingsDraft.h` header aliases the application-layer
  `SettingsDraft`. It is built only when the application is enabled, and it is
  tested headlessly with Qt Core.
- `keymist` is the Qt executable. It adds `Application`, `ApplicationPaths`,
  the Qt log adapter, and the main entry point. It links `keymist_application`,
  `keymist_lifecycle`, `keymist_configuration`, `keymist_ui`,
  `keymist_core`, and `Qt6::Widgets`. `Application` is the only place that
  converts main-window geometry between Qt's `QByteArray` and the Qt-free
  opaque `std::string` bytes stored by the settings contract.

The `MainWindow` and `SettingsDialog` are widgets, so they live in `src/ui`, not
in `src/app/window`. The application module owns lifecycle, the configuration
adapter, the command registry, the real command host callbacks, and the
decision to open the dialog; the UI module owns widgets and Qt adapters. The
states, startup order, shutdown, and exit codes are documented in
[Application lifecycle](APPLICATION_LIFECYCLE.md); the project session, media
import, timeline coordination, service ownership, and background-work rules are
documented in [Application services](APPLICATION_SERVICES.md); the settings
model, storage, validation, and migrations are documented in
[Application configuration](APPLICATION_CONFIGURATION.md); the dialog and its
action semantics are documented in
[Application settings UI](APPLICATION_SETTINGS_UI.md); commands and shortcuts
are documented in [Command system](COMMAND_SYSTEM.md).

### `src/ui/`

The Qt Widgets presentation layer. It currently contains `MainWindow`,
`CommandAction`, and `SettingsDialog` in the `keymist_ui` static library.
Future panels, dialogs, widgets, forms, and UI-specific controllers belong
here. `Qt6::Widgets` is a public usage requirement of this target; no
non-presentation target may link it.

Responsibilities are limited to presentation:

- present state owned by application services, the project session, or the
  command system;
- receive user input and translate it into command execution or a service /
  gateway call;
- display results, errors, validation feedback, and progress;
- keep widget-local editing state in a Qt-free workflow model where practical.

`SettingsDialog` edits an `application::SettingsDraft` and depends only on
`application::ApplicationSettingsGateway`; it never includes `QSettings` or
`ConfigurationService`, and `keymist_ui` does not link `keymist_configuration`.
`CommandAction` derives metadata, shortcuts, availability, and check state from
the Qt-independent `CommandRegistry` and only dispatches triggers through it;
`MainWindow` composes File-menu actions from the registry. The UI layer does not
implement command behavior or a second shortcut system. Keep UI code separate
from application lifecycle, persistence, and domain logic. A widget may display
or edit model data, but it must not become the owner of media, project,
timeline, audio, or effect algorithms.

Qt Model/View adapters (`QAbstractListModel`, `QAbstractTableModel`,
`QAbstractItemModel`, and proxies) are the preferred presentation mechanism
when a real collection view is introduced, such as a media library, bins,
sequence list, or recent-projects view. An adapter:

- is a presentation object in `keymist_ui`, owned by its view or parent widget;
- borrows or reads the authoritative domain/application collection instead of
  keeping a second copy of project, media, or timeline state;
- uses stable domain identities (`MediaSourceId`, `SequenceId`, and similar
  IDs) as persistent keys rather than row numbers or widget indices;
- emits granular insert/remove/change notifications (`beginInsertRows`,
  `endRemoveRows`, `dataChanged`, and so on) rather than resetting the model on
  every change;
- exposes display/edit roles, and forwards edits as commands or service calls
  rather than mutating domain objects from `setData()`.

Do not introduce an item model merely to wrap a single scalar preference; the
existing direct widgets over `SettingsDraft` are appropriate there. No Qt item
models exist yet; add one only with the first real collection view.

### `src/commands/`

The Qt-independent command system. It owns `CommandId`, `CommandMetadata`,
`CommandContext`, `CommandAvailability`, `CommandDefinition`, the
`CommandRegistry`, and structured shortcuts (`Key`, `KeyModifier`, `Shortcut`,
`ShortcutScope`, platform defaults, canonical text formatting/parsing). It has
no Qt dependency and no widgets; the application composition root owns one
registry and the UI adapts entries through `keymist_ui::CommandAction`. See
[Command system](COMMAND_SYSTEM.md) for APIs, execution and shutdown behavior,
shortcut conflict rules, error codes, undo boundaries, and guidance on when
direct calls remain preferable.

### `src/core/`

Shared foundations used by other modules. The thread-safe logging system, the
centralized error-handling system, the core value types, the UUID system, the
exact timebase system, and the frame-rate/video-standards system are implemented
in the `keymist_core` static library under
`include/keymist/core/` and `src/`. The value layer provides UUID-backed strong
identifiers, exact rational and time values, time ranges, Qt-free geometry,
color, versions, and byte sizes. The `time/` layer provides timebases,
timestamps, exact frame and sample rates, explicit rounding, project-time
bridges, frame alignment, and half-open frame ranges. The `video/` layer provides
exact video formats, resolutions, aspect and pixel ratios, scan metadata,
built-in presets, custom preset identity, sequence settings, source metadata,
and capability assessment. See
[Logging system](LOGGING_SYSTEM.md), [Error handling](ERROR_HANDLING.md),
[Core types](CORE_TYPES.md), [UUID system](UUID_SYSTEM.md),
[Timebase system](TIMEBASE_SYSTEM.md), and
[Frame rate and video standards](FRAME_RATE_AND_VIDEO_STANDARDS.md).
Application preferences are not a core responsibility; the Qt-free settings
contract and editable draft live in `src/application/`, and the `QSettings`
persistence adapter lives in `src/app/configuration/`.

Core must remain independent of Qt and the UI. Prefer the C++ standard library.
If a Qt type is unavoidable, isolate it behind a small interface or adapter
rather than spreading Qt through core. The Qt message handler is such an
adapter and lives in `src/app/logging/`, not in core.

### `src/media/`

Media metadata, file identification, importing, source abstractions, and media
information. FFmpeg is not integrated yet. When it is, all FFmpeg usage belongs
in this module so the rest of the codebase is shielded from its C API and
version differences.

### `src/project/`

The Qt-independent in-memory project domain model. It owns project identity,
metadata, project settings, sequences, tracks, clips, timeline placement,
markers, link groups, media assets, bins, and read-only validation. It reuses
Core identifiers, exact time values, time ranges, and `video::SequenceConfig`,
and it never touches the filesystem or media data.

The timeline data model is part of this module: `Sequence` owns tracks and
sequence markers, `Track` owns clips and derives content end and gaps, and
`Clip` owns its source range, optional link group, and clip markers. A separate
`keymist_timeline` data model is not introduced.

Project persistence is implemented by `keymist_project_io`, which constructs
these domain values and preserves identities. This module itself has no file or
JSON code. See [Project serialization](PROJECT_SERIALIZATION.md) for the file
format, version policy, and safe save/load rules.

Project persistence lives in `keymist_project_io`, not in this target. See
[Project serialization](PROJECT_SERIALIZATION.md) for the file format, version
policy, resource limits, safe save, and transactional load.

### `src/application/`

The Qt-independent application layer. It owns the active project session, its
path, dirty bit, validation report, and clock; the two-phase media import
workflow over `keymist_project`, `keymist_media`, and `keymist_project_io`; the
add/remove sequence timeline coordination; the explicit `ApplicationServices`
composition object; and the settings workflows that do not need Qt. It never
contains Qt, widgets, JSON, probing processes, media decoding, or domain
algorithms, and the domain and `project_io` modules never depend on it.

`ApplicationSettings.h` defines the schema/limit constants,
`ApplicationSettingsValues`, and the pure virtual
`ApplicationSettingsGateway` contract used by application-layer settings
workflows and implemented by infrastructure adapters. `SettingsDraft` owns the
editable copy, baseline, dirty state, validation, defaults, revert, and
transactional apply against that contract, so it is testable with a fake
gateway and no Qt. Storage details remain in `ConfigurationService`.

`ProjectSession` owns project lifecycle operations and validates every mutation
before publishing it. `MediaImportService` borrows the session and probe
service, prepares outside the project, and commits only on the owning thread
through the session. `TimelineService` owns only the sequence operations that
exist in the domain today. `ApplicationServices` owns its dependencies in the
order `ProjectSession -> ProbeService -> MediaImportService -> TimelineService`
so cleanup runs in reverse and no service outlives what it borrows. The
composition root links `keymist_application` and creates the aggregate during
startup. See [Application services](APPLICATION_SERVICES.md).

### `src/project_io/`

The Qt-independent project-file library. It owns the on-disk schema, the strict
JSON reader and deterministic writer, schema version checks, file-size and
resource limits, media path resolution, atomic save, and transactional load. It
constructs documents through the `keymist_project` factories and returns a
`ValidationReport` alongside a loaded document.

It never opens, probes, decodes, or relinks media, never updates `modifiedAt`
automatically, and never performs schema migration. The domain model remains free
of JSON and filesystem code. See
[Project serialization](PROJECT_SERIALIZATION.md).

### `src/timeline/`

Reserved for future timeline editing operations: trim, split, move, ripple,
link/unlink, undo/redo, and time mapping. Those operations will act on the
project-owned `Sequence`, `Track`, and `Clip` values; they must not introduce a
second timeline data model. Timeline code operates on data models, not widgets.
Timeline UI belongs in `src/ui`.

### `src/audio/`

Audio sources, playback, routing, and processing interfaces. The audio engine is
not implemented in 0.1.0. Keep real-time audio constraints out of the UI layer.

### `src/effects/`

Effect definitions, parameters, processing interfaces, and future effect
implementations. Effects operate on data and processing interfaces, not
widgets. Effect controls belong in `src/ui`.

### `resources/`

Static assets grouped by kind:

| Directory | Contents |
| --- | --- |
| `resources/icons/` | Application and toolbar icons. |
| `resources/images/` | Non-icon images such as illustrations or logos. |
| `resources/fonts/` | Bundled fonts, only when licensing allows redistribution. |
| `resources/themes/` | Stylesheets and theme data. |
| `resources/translations/` | Qt translation sources (`.ts`); compiled catalogs are build output. |
| `resources/about.txt` | Small application metadata resource. |

Add assets through `resources/resources.qrc` with a clear prefix, for example
`/icons` or `/translations`. Runtime paths then look like `:/icons/app.svg`.
Do not store generated files, build output, downloaded binaries, or temporary
assets here.

### `tests/`

Tests are separate from production code and are never linked into the
application. `tests/cpp20/` is the toolchain check, `tests/core/` contains the
logging, error-handling, core-type, timebase, UUID, and video GoogleTest suites,
`tests/commands/` contains the Qt-independent command identifier, registry,
execution, and shortcut suites, `tests/project/` contains the Qt-independent
project model and validation suites, `tests/project_io/` contains the
project-file round-trip, version, corruption, filesystem, and path suites,
`tests/application/` contains the Qt-independent project-session, media-import,
timeline-service, command-to-service bridge, application-services wiring and
lifetime, and application settings draft/gateway suites, and
`tests/app/` contains the Qt-independent application lifecycle and application
command tests, the headless configuration adapter tests, and conditionally the
Qt action adapter tests (built only when `keymist_ui` is available and run with
the offscreen platform).
`tests/support/` holds the small shared helpers (`TemporaryDirectory` and
file-reading utilities). GoogleTest is a test-only dependency configured in
`cmake/TestDependencies.cmake`. Target-graph architecture boundary checks are
registered as the CTest `keymist_architecture_boundaries` entry by
`cmake/ArchitectureChecks.cmake`; they are not GoogleTest cases and do not
build a production target. Future module tests belong in
`tests/<module>/`, for example `tests/timeline/`.

Keep test-specific fixtures and assets inside the test directory that uses them.
Do not make production targets depend on test code or GoogleTest. See
[Unit testing](../development/UNIT_TESTING.md) for the structure and commands.

### `docs/`

| Directory | Purpose |
| --- | --- |
| `docs/architecture/` | System architecture, module boundaries, and this structure document. |
| `docs/development/` | Compiler, build, packaging, and developer setup instructions. |
| `docs/decisions/` | Architecture decision records and their reasoning. |
| `docs/user/` | Future user-facing documentation. |

### `tools/development/`

Repository tooling that supports development but is not part of the application
build. Keep scripts small, documented, and optional. Do not add a tool when a
standard CMake, compiler, or Git command already solves the problem.

## 4. Header and source conventions

- Use `.h` for headers and `.cpp` for implementation files. Do not mix `.hpp`,
  `.cc`, or `.cxx` in new code.
- Public headers go in `src/<module>/include/keymist/<module>/`.
- Private headers and implementation files go in `src/<module>/src/`.
- Public headers are included by their module path:

  ```cpp
  #include "keymist/ui/MainWindow.h"
  #include "keymist/core/time/Timebase.h"
  ```

- Private headers are included relative to the module's source tree, for
  example `#include "internal/DecoderState.h"`.
- Use namespaces beginning with `keymist::`. Module code uses
  `keymist::<module>`, for example `keymist::core` or `keymist::ui`. The
  application composition root currently uses `keymist`.
- Name files after the primary type or responsibility. A class named
  `MediaImporter` lives in `MediaImporter.h` and `MediaImporter.cpp`.
- Do not expose implementation details through public headers. Keep private
  helpers in `src/` or an anonymous namespace.
- Do not create a header without a clear purpose. A declaration belongs in the
  header of the type or interface that owns it.
- Avoid duplicate definitions and duplicate utility functions. Put shared code
  in `core` once it is genuinely shared.

## 5. Dependency direction

The intended dependency direction is:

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

The arrows are a starting point, not a commitment to every future edge. The
stable rules are:

- `core` depends on no other Keymist module and does not depend on Qt or the UI.
- `app` is the composition root and may depend on every module. No module may
  depend on `app`. It is the only place that combines Qt Widgets with the
  persistence adapter and application services.
- `commands` is Qt-independent and depends only on `core`. It owns command IDs,
  metadata, contexts, availability checks, execution validation, and structured
  shortcuts. The UI adapts commands; it does not reimplement them.
- `ui` is the presentation layer. It may depend on `commands`, `application`
  (for Qt-free contracts and workflow models such as `ApplicationSettingsGateway`
  and `SettingsDraft`), `core`, and, later, on model modules through their public
  headers. `Qt6::Widgets` belongs only in `ui` and the executable composition
  root. `ui` must not depend on `configuration` or include `QSettings`; model
  modules, `commands`, and `application` must never depend on `ui`.
- `configuration` is an infrastructure adapter: `ConfigurationService`
  implements the Qt-free `application::ApplicationSettingsGateway` contract over
  `QSettings`. It may depend on `application` and `core`, and links `Qt6::Core`
  privately so its public headers and compile interface expose no Qt types. Raw
  key strings and all `QSettings` usage stay in `ConfigurationService.cpp`.
- `media`, `project`, `project_io`, `timeline`, `audio`, and `effects` depend on
  `core` where necessary. `project` also depends on `media` because a project
  media asset references a media source by identity. `project_io` depends on
  `project`, `media`, and `core`, but neither `project` nor `media` depends on
  `project_io`; persistence is a boundary around the domain, not part of it.
  `media` never depends on `project`. Cross-model dependencies are added only
  when they are justified, documented, and acyclic.
- `application` is Qt-independent and coordinates the existing domain and
  infrastructure modules for active project sessions, media import,
  sequence-level timeline operations, and the editable settings workflow. It
  depends on `project_io`, `project`, `media`, and `core`, but none of those
  modules depends on `application`. It also holds the settings contract and
  `SettingsDraft`; it does not depend on `commands`, `configuration`, `ui`, or
  Qt. `app` owns one `ApplicationServices` aggregate and one configuration
  adapter; future command handlers invoke services through explicit references
  wired at the composition level.
- Timeline placement, sequences, tracks, clips, markers, link groups, gaps, and
  duration are owned by `project`. A future `timeline` operation layer depends on
  `project` and must not duplicate those values.
- `media` owns media inspection. Metadata probing runs an optional external
  `ffprobe` executable behind the `ProbeBackend` interface; no FFmpeg library is
  linked. Decoding and playback are future layers. Other modules use media
  abstractions instead of invoking external tools directly.
- `timeline`, `audio`, and `effects` operate on data and interfaces, not
  widgets.
- Do not introduce circular dependencies. If two modules need each other,
  extract the shared contract into `core` or a narrow interface owned by one
  side.
- Do not add a dependency-injection framework. Pass explicit dependencies
  through constructors or small interfaces.
- The target graph is checked automatically. `cmake/ArchitectureChecks.cmake`
  writes each production target's direct link and interface dependencies into a
  build-tree manifest, and the CTest entry `keymist_architecture_boundaries`
  runs `cmake/CheckArchitecture.cmake` to reject Qt links on non-presentation
  targets, exposed (non-private) Qt usage on `keymist_configuration`, and
  disallowed layer edges. The check reads CMake target properties rather than
  scanning source text. When `KEYMIST_BUILD_APP=OFF`, it still validates every
  Qt-free target that is built.

A practical dependency check is: can the module be tested without linking the
UI? If not, the boundary is probably wrong.

### Ownership and lifetimes

- `Application` is the single GUI-thread composition root. It owns one
  `ConfigurationService`, one `CommandRegistry`, one `ApplicationServices`
  aggregate, and the top-level `ui::MainWindow` through `std::unique_ptr`;
  `QApplication` defines the process lifetime. Qt child widgets, layouts,
  actions, and dialogs are owned through Qt parent-child relationships.
- `ApplicationServices` owns `ProjectSession`, `ProbeService`,
  `MediaImportService`, and `TimelineService` by value in that dependency
  order. Destruction runs in reverse, so borrowing services die before
  `ProjectSession`, and probe workers are cancelled and joined before the
  session they must never observe is released.
- `ProjectSession` is the sole owner of the mutable active `ProjectDocument`.
  Domain values are ordinary copyable values used for transactional
  candidates. Services borrow the session and its project only for documented
  owning-thread calls or value-copy preparation; no reference escapes to a
  worker callback or UI callback.
- `SettingsDialog` is created on the stack for one modal invocation. It owns
  its `SettingsDraft` and borrows `ApplicationSettingsGateway` for the dialog's
  lifetime; `Application` keeps the gateway alive longer than the dialog.
  `SettingsDraft` borrows the gateway only while a method runs.
- `CommandAction` and future Qt model/view adapters borrow the registry,
  gateway, or domain/application collection they present; the borrowed object
  must outlive the adapter. Qt parent-child ownership or the owning
  `std::unique_ptr` tears adapters down first. Do not keep references to
  destroyed widgets, services, or sessions in callbacks, and do not introduce
  global singletons or cyclic ownership.
- Shutdown is reverse startup order: main window, command registry,
  application services and worker join, configuration save/release, then
  logging. See [Application lifecycle](APPLICATION_LIFECYCLE.md).

### Qt Model/View adapters

Use Qt Model/View only in the presentation layer when a real collection is
displayed, such as a media library backed by the active project/catalog, bins,
sequences, or a recent-projects list. An adapter is a presentation object in
`keymist_ui`, not a domain model:

- borrow or read authoritative state through application services or read-only
  domain collections instead of duplicating or owning project/media state;
- use stable domain identities (`MediaSourceId`, `SequenceId`, and similar
  IDs) for persistent indexes rather than row numbers or widget indices;
- expose roles for display and edit intent, and forward edits through commands
  or service calls instead of mutating domain objects from `setData()`;
- emit granular insert/remove/change notifications and reset the model only
  when the authoritative collection is replaced wholesale;
- deliver background-originated changes on the owning GUI thread only.

Do not add an item model merely to wrap a single scalar preference; direct
widgets over `SettingsDraft` remain appropriate. No Qt item model exists yet;
add one with the first real collection view.

### Background work and Qt delivery

Long-running work stays in Qt-free infrastructure/application APIs such as
`ProbeService` and `MediaImportService::prepareImportAsync()`. Progress,
cancellation, and completion are expressed with Qt-free values and handles;
`ProbeService` remains the only bounded worker pool with timeouts, cancellation,
and worker joining. Do not add a second pool or async framework in UI code.

Worker-thread callbacks must not touch widgets, event loops, `ProjectSession`,
or project state. A presentation adapter that observes asynchronous work
marshals value-only results back to the owning GUI thread through Qt's queued
invocation tied to a context object, checks that the target widget/adapter
still exists, and then updates its model or calls a service on that thread.
Cancellation is requested through the returned task/handle, and service
destruction joins workers before dependent state is released.

## 6. CMake organization

- The root `CMakeLists.txt` owns project-wide configuration: project metadata,
  options, C++20, and top-level subdirectories.
- `cmake/CompilerOptions.cmake` owns compiler validation, warnings, Release
  optimization, sanitizers, and Debug diagnostics.
- `cmake/PlatformConfig.cmake` owns the MSVC runtime, default build type,
  compile commands, and artifact directories.
- `cmake/Dependencies.cmake` owns dependency discovery, currently Qt and future
  FFmpeg.
- A module gets its own `CMakeLists.txt` only when it has real sources.
- New targets are named `keymist_<module>` and link `keymist_compile_options`.
- Public include directories are declared with `target_include_directories(... PUBLIC ...)`.
- Do not create empty libraries, placeholder targets, or global
  `include_directories()` calls.
- Add a module to `src/CMakeLists.txt` only when it contains implementation
  code and is needed by the build.

The current targets are:

| Target | Kind | Purpose |
| --- | --- | --- |
| `keymist_core` | Static library | Qt-independent foundations: logging, error handling, core value types, timebase, video standards, and UUID generation. |
| `keymist_commands` | Static library | Qt-independent command system: IDs, metadata, contexts, availability, registry, structured errors, and shortcuts. |
| `keymist_media` | Static library | Qt-independent media source and technical metadata model: identity, availability, metadata status, formats, codecs, streams, video/audio/image metadata, catalog, and validation. No probing, decoding, playback, or serialization. |
| `keymist_project` | Static library | Qt-independent in-memory project model: document ownership, sequences, tracks, clips, timeline placement, markers, link groups, media assets referencing `MediaSourceId`, bins, and validation. |
| `keymist_project_io` | Static library | Qt-independent project-file format: strict JSON reader/writer, schema, version checks, media path resolution, transactional load, and atomic save. |
| `keymist_application` | Static library | Qt-independent application layer: project session lifecycle and transactional replacement, two-phase media import, sequence-level timeline workflows, explicit service composition, and the Qt-free settings contract (`ApplicationSettingsGateway`, `ApplicationSettingsValues`) and editable `SettingsDraft`. |
| `keymist_lifecycle` | Static library | Qt-independent application state machine, startup order, cleanup stack, and real application command definitions/host interface. |
| `keymist_configuration` | Static library | Qt Core infrastructure adapter implementing `ApplicationSettingsGateway` over `QSettings`/`keymist.ini`; `Qt6::Core` is private and the public headers expose no Qt types. Contains only the compatibility `SettingsDraft.h` alias; the real draft lives in `keymist_application`. |
| `keymist_ui` | Static library | Qt Widgets presentation layer: main window, registry-backed `CommandAction` adapter, application settings dialog, and future Qt item-model adapters. Links `keymist_application` privately for Qt-free contracts; never links `keymist_configuration`. |
| `keymist` | Executable | Application entry point and composition root; the only target combining Qt Widgets with the persistence adapter and application services. |
| `keymist_cpp20_check` | Executable | C++20 toolchain verification. |
| `keymist_core_tests` | Executable | GoogleTest suites for logging, error handling, core types, time, video, and UUID, discovered as individual CTest entries. |
| `keymist_commands_tests` | Executable | GoogleTest suites for command IDs, registry behavior, execution/errors/contexts/availability/reentrancy/shutdown, and shortcuts, discovered as individual CTest entries. |
| `keymist_media_tests` | Executable | GoogleTest suites for the media source and metadata model, discovered as individual CTest entries. |
| `keymist_project_tests` | Executable | GoogleTest suites for the project model and validation, discovered as individual CTest entries. |
| `keymist_project_io_tests` | Executable | GoogleTest suites for project-file round trips, versioning, corruption, limits, filesystem safety, and media paths, discovered as individual CTest entries. |
| `keymist_application_tests` | Executable | GoogleTest suites for project-session lifecycle, media-import coordination, timeline-service operations, command-to-service integration, ApplicationServices wiring and lifetimes, and the Qt-free settings draft/gateway workflow, discovered as individual CTest entries. |
| `keymist_app_tests` | Executable | GoogleTest suites for the application lifecycle and real application command registration/invocation, discovered as individual CTest entries. |
| `keymist_configuration_tests` | Executable | Headless Qt Core GoogleTest suite for the INI settings adapter and draft integration (built only when Qt is configured), discovered as individual CTest entries. |
| `keymist_ui_tests` | Executable | Conditional Qt action adapter tests (built only when `keymist_ui` exists), discovered as individual CTest entries and run with the offscreen Qt platform. |
| `keymist_architecture_boundaries` | CTest script check | Generated from CMake target properties and run as a CTest test; enforces Qt/layer link boundaries without scanning source text. |
| `keymist_test_support` | Interface | Header-only `TemporaryDirectory` and file helpers shared by test targets. |

## 7. Where new files should go

| New work | Location |
| --- | --- |
| Application startup or shutdown | `src/app/` |
| Application preference contract, editable settings draft (`ApplicationSettingsGateway`, `ApplicationSettingsValues`, `SettingsDraft`), active project session, project lifecycle, media-import coordination, sequence-level timeline service, or application service composition | `src/application/include/keymist/application/`, `src/application/src/` |
| Application preference persistence (`QSettings`/INI adapter implementing `ApplicationSettingsGateway`) | `src/app/configuration/` (keep `Qt6::Core` private; do not expose Qt types or the concrete adapter to `src/ui`) |
| Command ID, metadata, registry, context, availability, shortcut model, or application command registration | `src/commands/include/keymist/commands/`, `src/commands/src/`, or `src/app/application/ApplicationCommands.*` for real application commands |
| Settings dialog or settings-specific widget | `src/ui/include/keymist/ui/`, `src/ui/src/` |
| Qt action adapter for a registered command | `src/ui/include/keymist/ui/CommandAction.h`, `src/ui/src/CommandAction.cpp` (existing adapter; do not create a second shortcut path) |
| Main window, panel, dialog, widget, or form | `src/ui/include/keymist/ui/`, `src/ui/src/`, `src/ui/forms/` for `.ui` files |
| Shared type, time abstraction, error, or logger interface | `src/core/include/keymist/core/`, `src/core/src/` |
| Media metadata, importer, or source abstraction | `src/media/include/keymist/media/`, `src/media/src/` |
| Project identity, metadata, settings, sequence, track, clip, media asset, bin, or validation | `src/project/include/keymist/project/`, `src/project/src/` |
| Project file schema, JSON, save/load, versioning, or media path resolution | `src/project_io/include/keymist/project_io/`, `src/project_io/src/` |
| Track, clip, marker, link, gap, or duration data | `src/project/include/keymist/project/`, `src/project/src/` |
| Timeline editing operation, undo/redo, or time mapping | `src/timeline/include/keymist/timeline/`, `src/timeline/src/` |
| Audio source, routing, or processing interface | `src/audio/include/keymist/audio/`, `src/audio/src/` |
| Effect definition, parameter, or processing interface | `src/effects/include/keymist/effects/`, `src/effects/src/` |
| Icon, image, font, theme, or translation | The matching `resources/` subdirectory, registered in `resources.qrc` |
| Module test | `tests/<module>/` |
| Architecture or structure document | `docs/architecture/` |
| Build, compiler, or packaging guide | `docs/development/` |
| Decision record | `docs/decisions/` |
| User documentation | `docs/user/` |
| Development-only script or helper | `tools/development/` |

## 8. Where new modules should be introduced

When a new module is justified:

1. Create `src/<module>/` with only the subdirectories that contain real files.
2. Add `src/<module>/CMakeLists.txt` with a `keymist_<module>` target.
3. Link `keymist_compile_options` and any required module dependencies.
4. Declare public headers through `target_include_directories(... PUBLIC ...)`.
5. Add `add_subdirectory(<module>)` to `src/CMakeLists.txt` when the module is
   part of the build. Order it after the modules it depends on.
6. Add tests under `tests/<module>/` and register them with CTest.
7. Document the new responsibility and dependency edges in this file and in
   [Architecture overview](overview.md).
8. Add an architecture decision record if the boundary or dependency direction
   is expensive to change.

Do not create the module directory, target, and test directory in advance just
to fill out the tree. A reserved `.gitkeep` boundary is enough until real work
begins.

## 9. Repository hygiene

- `build/` is generated output and is ignored by `.gitignore`.
- Do not commit binaries, PDBs, object files, generated Qt files, or IDE state.
- Keep temporary files outside the source tree.
- Use `.gitkeep` only to reserve an intentionally empty directory. Remove it
  when the directory receives real content.
- Update include paths, CMake references, and `resources.qrc` whenever a file
  moves.
- Keep documentation links valid when directories change.

## 10. Validation checklist

After a structural change:

1. Confirm every tracked file has a clear location and owner.
2. Search for stale include paths and CMake references.
3. Verify Qt resource paths still match `resources.qrc`.
4. Configure and build Debug and Release.
5. Run the available tests, including
   `ctest --test-dir <build-dir> -C <config> -R keymist_architecture_boundaries -V`
   for target-graph changes. With `KEYMIST_BUILD_APP=OFF`, verify the Qt-free
   targets and the architecture check; compile and manually verify Qt targets
   on a machine with Qt 6.
6. Start the application and confirm the window still appears (when a Qt
   toolchain is available).
7. Check `git status` for generated files before committing.
