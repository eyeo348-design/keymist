# Application configuration

This document describes the application-level configuration system added in
version 0.1.0. It stores user preferences that belong to the Keymist
application, not to an individual editing project.

The implementation is split across a Qt-free contract and a Qt Core
infrastructure adapter:

- `src/application/include/keymist/application/ApplicationSettings.h` defines
  the schema/default constants, the `ApplicationSettingsValues` snapshot, and
  the Qt-free `ApplicationSettingsGateway` contract;
- `src/application/include/keymist/application/SettingsDraft.h` and
  `src/application/src/SettingsDraft.cpp` implement the non-visual editable
  draft against that contract;
- `src/app/configuration/ConfigurationService.h` and
  `src/app/configuration/ConfigurationService.cpp` implement the gateway over
  one `QSettings` INI file, with explicit defaults, validation, migration, and a
  schema version. `src/app/configuration/SettingsDraft.h` is only a
  compatibility alias for the application-layer draft.

`keymist_core` stays Qt-independent, `keymist_application` contains the
Qt-free settings workflow, and `Qt6::Core` is a private dependency of
`keymist_configuration`.

## 1. Purpose

The configuration system provides:

- one place for application preferences instead of scattered setting keys;
- typed accessors with documented defaults;
- validation of values loaded from disk;
- persistence across restarts;
- a lightweight schema version for future migrations;
- a data-only recent-projects list;
- main-window geometry restoration through the application layer.

It is not a project file format or a general-purpose serialization framework.
The settings dialog is a separate UI layer that edits this service through
`SettingsDraft`; see [Application settings UI](APPLICATION_SETTINGS_UI.md).

## 2. Application settings versus project settings

| Kind | Owner | Stored in | Examples |
| --- | --- | --- | --- |
| Application settings | Keymist application | Per-user `keymist.ini` | Window geometry and restore preference, recent project paths, recent-list limit |
| Project settings | One editing project | The future project file | Resolution, frame rate, aspect ratio, timeline, media references, project-specific preferences |

Project settings must never be written into `keymist.ini`. The project module
does not exist yet, so this task does not implement project persistence. The
recent-projects list stores only paths; it does not load, inspect, or modify the
projects those paths point to.

## 3. Architecture and responsibilities

| Component | Responsibility |
| --- | --- |
| `ApplicationSettingsGateway` | Qt-free application-layer contract (`keymist/application/ApplicationSettings.h`) for reading the editable settings, read-only status, and applying a complete snapshot transactionally |
| `keymist_application` | Qt-independent static library containing `ApplicationSettingsValues`, the gateway contract, and the editable `SettingsDraft` workflow; links `keymist_core`, `keymist_media`, `keymist_project`, `keymist_project_io`, and compile options |
| `keymist_configuration` | Infrastructure adapter target implementing the gateway over `QSettings`; its public headers expose no Qt types and it links `keymist_application`, `keymist_core`, and privately `Qt6::Core` |
| `ConfigurationService` | Loads and saves the INI file, validates values, applies defaults, owns the schema version and recent-projects list, and implements transactional `applySettings()` for a complete snapshot |
| `SettingsDraft` | Qt-free editable copy in `keymist_application`; tracks the baseline, dirty state, validation, defaults, and clear-list request, and calls the gateway only on apply |
| `Application` | Creates the service during startup, restores window geometry when enabled by converting opaque geometry bytes at the Qt boundary, opens the settings dialog with the gateway reference, and saves during shutdown |
| `MainWindow` | Provides the Qt geometry data through inherited `saveGeometry()` / `restoreGeometry()` and owns the registry-backed File menu `CommandAction`s; it does not know about persistence or command behavior |
| `SettingsDialog` | Qt Widgets dialog that edits a `SettingsDraft` and talks only to `ApplicationSettingsGateway` |
| `ApplicationPaths` | Supplies the platform configuration directory through `QStandardPaths` |

Rules:

- `keymist_core` remains Qt-independent. The settings contract and draft are in
  `keymist_application`; `ConfigurationService` is the infrastructure adapter
  in `src/app/configuration/` because it uses `QSettings`.
- `QSettings` is private to `ConfigurationService.cpp` behind a private
  `SettingsBackend` implementation type; no other code includes or constructs
  it, and the public header exposes only `std::string` / `std::filesystem`
  values plus the Qt-free gateway types.
- Window geometry crosses the contract as opaque `std::string` bytes. `Application`
  converts between `QByteArray` and `std::string` only at the Qt boundary; the
  existing INI `@ByteArray` encoding is preserved by `QSettings`.
- Callers use typed methods such as `recentProjectsLimit()` and
  `setMainWindowGeometry()`, not raw key strings.
- The service is created once and owned by `Application`. There is no
  singleton and no background persistence thread.
- The service is used on the GUI thread only. It is not thread-safe and must not
  be shared between threads.
- `keymist_ui` does not link `keymist_configuration`; it depends only on the
  Qt-free gateway contract and draft from `keymist_application`.

## 4. Persistence backend and format

- Backend: Qt 6 `QSettings`.
- Format: `QSettings::IniFormat`.
- Encoding: UTF-8, the Qt 6 default for INI files.
- File name: `keymist.ini`.
- The file path is explicit; the service never relies on the current working
  directory or the installation directory.
- The parent directory is created when missing. If it cannot be created, the
  service reports a write failure and remains read-only.

INI was chosen because it is human-readable, easy to inspect and back up, and
sufficient for the small set of scalar values and one path list. It does not
require a third-party JSON or YAML library.

## 5. Storage locations

The configuration directory comes from
`QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)`, resolved
by `ApplicationPaths`. Keymist currently has no organization name, so the
application name alone determines the directory.

| Platform | Configuration directory | Settings file |
| --- | --- | --- |
| Windows | `%LOCALAPPDATA%\Keymist` | `%LOCALAPPDATA%\Keymist\keymist.ini` |
| Linux | `~/.config/Keymist` (XDG configuration directory) | `~/.config/Keymist/keymist.ini` |

The Windows location was verified with Qt 6.8.3, which resolved
`AppConfigLocation` to `C:/Users/<user>/AppData/Local/Keymist`. The Linux path
follows Qt's documented XDG behavior and has not been executed in this
environment.

If an organization name is added later, Qt may insert it into the per-user path.
Changing that layout is a migration concern and must be documented before it is
done.

The file is never stored in the source tree, the build tree, the current working
directory, or the installation directory.

## 6. Initial supported settings

Only settings for features that exist are exposed.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `meta/schemaVersion` | integer | `1` | Configuration schema version. Internal; not a user preference. |
| `ui/mainWindowGeometry` | opaque bytes (`QByteArray` in the INI via `QSettings`) | empty | Opaque `QMainWindow::saveGeometry()` data stored as `std::string` by the contract and written during shutdown. |
| `ui/restoreWindowGeometry` | boolean | `true` | When false, startup does not restore and shutdown does not save the main-window geometry. |
| `project/recentProjects` | string list | empty | Normalized absolute project paths, most recent first. |
| `project/recentProjectsLimit` | integer | `10` | Maximum number of recent project entries; valid range `1` to `50`. |

These are the only keys the service writes. The user-editable subset is
`ui/restoreWindowGeometry` and `project/recentProjectsLimit`; the recent-projects
list can be cleared from the settings dialog.

Intentionally **not** implemented:

- **Language and theme.** Keymist has no translation or theme system yet, so a
  stored preference would have no effect.
- **Preview quality.** There is no preview or media pipeline yet.
- **Autosave and autosave interval.** There is no autosave system.
- **Session restore and reopen-last-project.** There is no session or project
  loading system.
- **Dock layout.** The main window has no docks or toolbars to persist.

These are added when the corresponding feature exists, using the procedure in
section 14. Adding a fake setting now would mislead users and future
maintainers.

## 7. Defaults and typed access

Defaults are compile-time constants in
`keymist/application/ApplicationSettings.h`:

- `kCurrentSchemaVersion = 1`
- `kDefaultRecentProjectsLimit = 10`
- `kMinRecentProjectsLimit = 1`
- `kMaxRecentProjectsLimit = 50`
- `kDefaultRestoreWindowGeometry = true`

The service exposes:

- `mainWindowGeometry()` / `setMainWindowGeometry()` over opaque `std::string`
  bytes
- `restoreWindowGeometry()`
- `recentProjects()`
- `recentProjectsLimit()` / `setRecentProjectsLimit()`
- `addRecentProject()`, `removeRecentProject()`, `clearRecentProjects()`
- `applySettings(values, clearRecentProjects)` for the complete editable
  snapshot, satisfying `ApplicationSettingsGateway`
- `schemaVersion()`, `isLoaded()`, `isReadOnly()`, `hasPendingChanges()`

The raw key strings exist only inside `ConfigurationService.cpp`. A caller
cannot accidentally use a different spelling.

## 8. Validation and fallback behavior

Every value read from disk is treated as untrusted.

| Situation | Behavior |
| --- | --- |
| Settings file does not exist | First launch. Defaults are used; the schema version is written on the next save. |
| Schema version missing | Treated as first launch or a pre-versioning file. Defaults are used and the current version is written on save. |
| Schema version is not a number or is negative | Warning logged; current version is used; known settings are preserved. |
| Schema version is newer than supported | Known settings are read, but the service becomes read-only. The newer file is never downgraded or overwritten. |
| Recent-projects limit is not a number | Warning logged; default `10` is used. |
| Recent-projects limit is outside `1..50` | Warning logged; value is clamped to the nearest bound. |
| Recent-projects value is not a string list | Warning logged; the list is ignored and the key is rewritten on save. |
| Recent-projects entry is empty or relative | Warning logged; the entry is skipped and the cleaned list is rewritten on save. |
| Duplicate recent-projects entries | Duplicates are removed, keeping the first occurrence in file order. |
| Recent-projects list exceeds the limit | The list is truncated to the limit. |
| Main-window geometry is not a byte array | Warning logged; the value is ignored and removed on save. |
| Restore-geometry value is not a recognized boolean | Warning logged; the default `true` is used and the key is rewritten on save. |
| Saved geometry is invalid | `restoreGeometry()` returns false; the default size is used. |
| Saved geometry is off-screen | Qt's `restoreGeometry()` adjusts the window onto an available screen. |
| Settings snapshot has an out-of-range limit | Apply fails with `InvalidArgument`; nothing is written. |
| Settings are applied while read-only | Apply fails with `FileAccessDenied`; nothing is written. |
| Settings file cannot be written during Apply/OK | The in-memory snapshot is rolled back, cached `QSettings` values are discarded by reopening the file, and the error is returned to the dialog; the draft stays dirty. |
| Settings directory cannot be created | Load fails, the service is read-only, and the error is reported once. |
| Settings file cannot be read or parsed | Load fails, the service is read-only, and the error is reported once. The damaged file is not overwritten. |
| Settings file cannot be written during shutdown | Save returns an error; the application reports it once. |

A missing file or missing individual key is normal and is not treated as an
error. Invalid individual values fall back without discarding the rest of the
file.

## 9. Error handling and logging integration

The service uses the existing Keymist error system:

- failures return `keymist::core::errors::Result<void>`;
- errors are created with `makeError()` and
  `ErrorCategory::Configuration`;
- `FileReadFailed`, `FileWriteFailed`, `ResourceUnavailable`, and
  `InternalFailure` distinguish the failure class;
- the service adds `module("configuration")` and a detail string with the file
  path and `QSettings::status()` when available;
- `Application` calls `core::errors::report()` once, at the layer that decides
  the outcome.

Logging rules:

- validation fallbacks and read-only mode use `KEYMIST_LOG_WARN`;
- the configuration path and schema version are logged at `Info` during
  startup;
- the service does not log the same write failure that it returns to the
  caller; `Application` reports it once during shutdown;
- a missing file is not logged as an error.

## 10. Schema versioning and migration

The schema version is stored under `meta/schemaVersion`.

Current behavior:

1. A missing version is treated as a first launch or a pre-versioning file.
2. A version lower than the current version runs `migrate(fromVersion)`.
3. A version equal to the current version needs no work.
4. A version newer than the current version makes the service read-only, so an
   older application cannot downgrade the file or remove unknown keys.

The only defined migration is `0 -> 1`, which changes nothing because version 0
is the implicit layout used before the version key existed. The migration loop
and `switch` in `ConfigurationService::migrate()` are the extension point.

To add a schema change:

1. Increment `kCurrentSchemaVersion`.
2. Add a `case` for the previous version in `migrate()`.
3. Read the old representation and write the new one, or convert values in
   place.
4. Add a test that starts from the old version and checks that unrelated
   settings are preserved.
5. Update this document and the settings table.

Do not reset the whole file because one value is invalid. Preserve unknown keys;
`QSettings` keeps them when the service writes its known keys.

## 11. Recent projects behavior

The recent-projects list is a data/service feature only. There is no
recent-projects menu or project loading yet.

- `addRecentProject(path)` converts the path to an absolute, lexically
  normalized path.
- Windows path comparison is case-insensitive; Linux comparison is
  case-sensitive.
- Adding the entry that is already first is a no-op and returns `false`.
- Adding an existing entry elsewhere moves it to the front.
- The list is truncated to `recentProjectsLimit()`.
- `removeRecentProject(path)` removes a matching entry; it never deletes the
  project file.
- `clearRecentProjects()` empties the list.
- Missing files are kept. A project may live on a removable or temporarily
  unavailable drive, and silently dropping it would lose useful history.
- Relative paths are rejected because they depend on the current working
  directory.

Changes are kept in memory and written on `save()`. The application calls
`save()` during normal shutdown, so opening a project does not cause a disk
write per interaction.

## 12. Application lifecycle integration

Startup order in `Application::startUp()`:

1. Resolve runtime paths and create the log directory.
2. Initialize logging.
3. Initialize error-handling integration (already value-based).
4. Create and load the configuration service.
5. Create the command registry and register the real application commands.
6. Construct the main window with the registry and add the registry-backed
   **File > Settings** and **File > Exit** actions, then restore its geometry
   when `ui/restoreWindowGeometry` is enabled.
7. Connect shutdown handlers.
8. Mark the lifecycle ready and start the event loop.

**File > Settings** is the `application.settings.open` command. Its registered
handler invokes `Application::openSettings()`, which opens a modal
`SettingsDialog` owned by `Application` and passes the configuration service
through its `ApplicationSettingsGateway` interface. The dialog edits a
`SettingsDraft`; Apply and OK call `SettingsDraft::apply()` with the gateway,
which delegates to `ConfigurationService::applySettings()`, while Cancel
discards the draft. The application passes identity and build metadata to the
dialog but keeps persistence in the service. See
[Command system](COMMAND_SYSTEM.md).

Shutdown runs cleanup in reverse order:

1. Stop accepting work (`aboutToQuit` requests shutdown).
2. `shutdownMainWindow()` stores the current geometry in the service when
   geometry restoration is enabled, then releases the window and its command
   actions.
3. `shutdownCommands()` shuts down and releases the command registry.
4. `shutdownConfiguration()` calls `save()` and reports a write failure once.
5. Logging is flushed and shut down.
6. The lifecycle reaches `Stopped`.

The configuration service is registered before the main window, so its cleanup
runs after the main window has contributed its geometry. This is the ordering
that makes the single shutdown write complete.

If the platform cannot provide a configuration directory, or the settings file
cannot be read, the application continues with defaults. Configuration is
optional for startup; it must not prevent the editor from opening.

## 13. Testing approach

`tests/app/configuration/configuration_test.cpp` and
`tests/app/configuration/settings_draft_test.cpp` contain the GoogleTest suites
for `keymist_configuration_tests`. The Qt-free draft/workflow contract against
a fake gateway is covered independently by
`tests/application/application_settings_test.cpp` in
`keymist_application_tests`.

The tests:

- use `TemporaryDirectory` for every file, so real user configuration is never
  touched;
- run headlessly with Qt Core only, without a `QApplication` or a window;
- cover defaults, valid reads, writes, reconstruction, invalid values, missing
  values, clamping, schema version handling, read-only newer files, unknown-key
  preservation, recent-project behavior, invalid storage paths, and shutdown
  cleanup ordering;
- cover draft dirty tracking, revert, defaults, validation, apply, clear-list
  behavior, read-only rejection, and write-failure rollback;
- verify that only the five application settings keys are written, so project
  data is not stored globally;
- verify the Qt-free draft workflow against a fake gateway (baseline, dirty
  tracking, revert, defaults, validation, apply, clear-list, read-only
  rejection, and failure rollback) without linking Qt;
- verify the CMake target graph with `keymist_architecture_boundaries`, which
  rejects Qt links on non-presentation targets and public Qt dependencies on
  `keymist_configuration`.

Widget behavior is not covered by automated tests; the dialog is verified
manually when a Qt toolchain is available. See
[Application settings UI](APPLICATION_SETTINGS_UI.md).

Run them with:

```powershell
ctest --preset windows-msvc-debug -R Configuration --output-on-failure
```

```bash
ctest --preset linux-gcc-debug -R Configuration --output-on-failure
```

The configuration tests are only built when `KEYMIST_BUILD_APP=ON`, because the
service depends on Qt Core. The lifecycle and core tests still build without
Qt.

## 14. How to add a new setting safely

1. Decide that the setting is an **application** preference, not project data.
2. Add a documented default constant or reuse an existing default.
3. Add a private member and a typed getter/setter to
   `ConfigurationService` for storage/read-only metadata, or add the
   user-editable field to `ApplicationSettingsValues` in
   `keymist_application` when the draft/gateway contract must carry it.
4. Add the key string in the anonymous namespace of
   `ConfigurationService.cpp`.
5. Read and validate the value in `load()`; fall back safely and mark the
   service dirty when the stored value must be corrected.
6. Write the value in `save()`.
7. Add/extend the value in `ApplicationSettingsValues`, the gateway contract
   if needed, and `SettingsDraft` with its validation rules.
8. Add the control to the appropriate settings page and connect it to the
   draft. Do not include `QSettings` or `ConfigurationService` in the widget.
9. If the value changes meaning or encoding, increment
   `kCurrentSchemaVersion` and add a migration.
10. Add the key, type, default, and validation rules to this document and to
    [Application settings UI](APPLICATION_SETTINGS_UI.md).
11. Add tests for the default, a valid value, an invalid value, persistence,
    apply, and rollback where applicable.
12. Do not expose a setting for a feature that does not exist yet.

Keep the set small. A preference that no code reads is a maintenance burden.

## 15. Security and privacy

`keymist.ini` is plain text. `QSettings` does not encrypt values.

Do not store:

- passwords or passphrases;
- authentication tokens;
- API secrets or private keys;
- credentials for remote services;
- sensitive personal data that is not required for the application to work.

If secure credential storage is needed later, evaluate the operating-system
credential facility (Windows Credential Manager, freedesktop Secret Service, or
a platform keychain) as a separate decision. Do not add encryption to
`QSettings` as an ad-hoc measure.

Recent project paths reveal file locations, so they are kept only in the
per-user configuration directory and are never logged as a whole list. The
configuration path itself is logged for diagnostics.

## Related documentation

- [Application settings UI](APPLICATION_SETTINGS_UI.md) — the dialog, pages,
  draft model, and action semantics.
- [Application lifecycle](APPLICATION_LIFECYCLE.md) — startup, shutdown, and
  cleanup ordering.
- [Error handling](ERROR_HANDLING.md) — `Result`, error codes, and reporting.
- [Logging system](LOGGING_SYSTEM.md) — levels and the `KEYMIST_LOG_*` macros.
- [Project structure](PROJECT_STRUCTURE.md) — target layout and module
  boundaries.
- [Unit testing](../development/UNIT_TESTING.md) — GoogleTest and CTest.
