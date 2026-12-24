# Application settings UI

This document describes the Application Settings dialog introduced in version
0.1.0. The dialog is a Qt 6 Widgets interface over the existing application
configuration system; it is not a second settings store.

The implementation is in:

- `src/ui/include/keymist/ui/SettingsDialog.h`
- `src/ui/src/SettingsDialog.cpp`
- `src/application/include/keymist/application/ApplicationSettings.h`
- `src/application/include/keymist/application/SettingsDraft.h`
- `src/application/src/SettingsDraft.cpp`
- `src/app/configuration/ConfigurationService.h`
- `src/app/configuration/ConfigurationService.cpp`
- `src/app/configuration/SettingsDraft.h` (compatibility alias only)

## 1. Purpose and scope

The settings UI gives users one place to inspect and change application-wide
preferences. It is deliberately small and only exposes settings that are read by
real code.

In scope:

- a modal application settings dialog opened from **File > Settings**;
- sidebar navigation between General, Projects, Storage, and About;
- editing of the window-geometry preference and the recent-projects limit;
- clearing the recent-projects list;
- read-only configuration and build information;
- dirty tracking, validation, and explicit Apply/Cancel/OK behavior.

Out of scope:

- project settings, which belong to each project file;
- a theme or language system;
- autosave, preview quality, session restore, or dock layout;
- a generic settings framework, schema editor, or plugin system;
- persistence logic inside widgets.

## 2. Exposed settings and deliberate omissions

| Category | Control | Backing behavior |
| --- | --- | --- |
| General | **Restore window size and position on startup** | `ui/restoreWindowGeometry`; `Application` restores and saves `QMainWindow` geometry only when enabled. The preference takes effect on the next start. |
| Projects | **Remember up to N projects** | `project/recentProjectsLimit`; validated to `1..50` and used to truncate the recent-projects list. |
| Projects | **Clear Recent Projects** | Clears `project/recentProjects` only after confirmation and a successful apply. Project files are never deleted. |
| Storage | Configuration path and writable/read-only status | Read-only view of `ConfigurationService::settingsFile()` and `isReadOnly()`. |
| Storage | **Open Configuration Folder** | Opens the directory containing `keymist.ini` with `QDesktopServices`. |
| About | Application name, version, build type, commit, Qt runtime, settings file | Read-only build and identity information. |

The following categories are intentionally absent because Keymist has no
behavior behind them:

- **Appearance.** There is no theme engine, accent-color system, or font
  preference.
- **Performance.** There is no cache, proxy, playback, or render pipeline to
  configure.
- **Autosave.** There is no autosave system or interval.
- **Language.** There is no translation system.
- **Session restore.** There is no project or session loading.
- **Storage location.** The configuration path is resolved by the platform and
  is not user-selectable.

Adding a visible control for any of these would be decorative and is prohibited.

## 3. Architecture and layering

| Component | Responsibility |
| --- | --- |
| `SettingsDialog` | Builds the widgets, renders pages, and translates user actions into draft operations. It depends only on `ApplicationSettingsGateway` and `SettingsDraft`, and never includes or constructs `QSettings` or `ConfigurationService`. |
| `SettingsDraft` | Qt-free editable copy of the user-facing settings in `keymist_application`. Tracks the baseline, dirty state, validation, defaults, and the clear-recent request, and applies through `ApplicationSettingsGateway`. |
| `ApplicationSettingsGateway` | Qt-free application-layer contract in `keymist_application` implemented by the infrastructure adapter. Exposes current values, read-only state, recent-project count, and transactional `applySettings()`. |
| `ConfigurationService` | The only persisted settings source, in `keymist_configuration`. Validates, applies, and writes a complete settings snapshot transactionally over `QSettings`; implements `ApplicationSettingsGateway`. |
| `Application` | Owns the configuration service and the main window, opens the dialog with the gateway interface, converts Qt geometry bytes at the boundary, and supplies identity/build metadata. |
| `MainWindow` | Owns registry-backed `CommandAction` entries for **File > Settings** and **File > Exit**. It does not know about persistence or implement command behavior. |
| `CommandRegistry` / `ApplicationCommands` | Register `application.settings.open` and `application.exit` and route their execution to the real `ApplicationCommandHost` callbacks. The settings command reports unavailable when configuration is absent. |
| `keymist_ui` | Qt Widgets static library containing `MainWindow`, `CommandAction`, and `SettingsDialog`; links `keymist_commands`, `keymist_compile_options`, `Qt6::Widgets` publicly and `keymist_application`, `keymist_core` privately. It does not link `keymist_configuration`. |
| `keymist_application` | Qt-independent static library containing `ApplicationSettingsValues`, the gateway contract, and `SettingsDraft` alongside the application services. |
| `keymist_configuration` | Qt Core infrastructure adapter containing `ConfigurationService` and the compatibility `SettingsDraft.h` alias; links `keymist_application` and `keymist_core` publicly and `Qt6::Core` privately. Its public headers expose no Qt types. |

Dependency direction:

```text
keymist (executable)
  -> keymist_ui (Qt Widgets presentation)
       -> keymist_commands (Qt-independent)
            -> keymist_core (Qt-independent)
       -> keymist_application (Qt-independent; gateway + SettingsDraft)
            -> keymist_core, keymist_media, keymist_project, keymist_project_io
  -> keymist_configuration (Qt Core infrastructure adapter)
       -> keymist_application (implements ApplicationSettingsGateway)
       -> keymist_core (Qt-independent)
  -> Qt6::Widgets (executable makes the composition)
```

`keymist_core`, `keymist_application`, `keymist_commands`, `keymist_lifecycle`,
`keymist_media`, `keymist_project`, and `keymist_project_io` remain
Qt-independent. `SettingsDraft` lives in `keymist_application`, not in the UI
library and not in the configuration adapter, so its workflow can be tested
without Qt or a window. The target graph is checked automatically by
`keymist_architecture_boundaries`.

Rules:

- Widgets edit a draft; they do not write settings.
- Only `SettingsDraft::apply()` validates the draft and calls
  `ApplicationSettingsGateway::applySettings()`; the concrete adapter remains
  behind the contract.
- Raw key strings and `QSettings` stay inside `ConfigurationService.cpp`.
- The dialog receives plain metadata strings, so the UI module does not depend on
  the lifecycle module.
- The dialog is created for one invocation and destroyed when it closes. It owns
  its `SettingsDraft` and borrows the gateway; `Application` keeps the
  configuration service alive longer than the dialog. There is no global
  settings dialog or singleton.

## 4. Dialog structure and navigation

The dialog is a modal `QDialog` with:

- a fixed-width sidebar (`QListWidget`) listing General, Projects, Storage, and
  About;
- a `QStackedWidget` content area whose page follows the selected sidebar row;
- an optional read-only banner above the body;
- a status line for unsaved, saved, default-restored, and error messages;
- a bottom action row with **Restore Defaults**, **Cancel**, **Apply**, and
  **OK**.

The palette is a restrained dark desktop theme defined in one dialog style
sheet. It uses a dark neutral background, lighter panel borders, muted secondary
text, and one blue accent for the default button. The dialog does not change the
application-wide palette.

Keyboard behavior follows Qt conventions:

- `Escape`, **Cancel**, and the window close button all ask for confirmation
  when the draft is dirty;
- **OK** is the default button;
- tab order follows the visible controls.

## 5. General page

The General page contains one real preference:

- **Restore window size and position on startup** (`QCheckBox`).

When enabled, `Application::restoreMainWindowGeometry()` calls
`QMainWindow::restoreGeometry()` with the stored byte array, and
`Application::shutdownMainWindow()` saves the current geometry. When disabled,
neither operation runs, but the previously stored geometry is kept so
re-enabling the preference restores the last saved layout.

The page states that the preference applies on the next start. The current
window is not resized when the checkbox changes.

## 6. Projects page

The Projects page contains:

- a `QSpinBox` for the recent-projects limit, range `1..50`, suffix
  `" projects"`;
- a summary of how many recent projects are currently remembered;
- a **Clear Recent Projects** button;
- an inline validation label.

Lowering the limit removes the oldest entries only when the draft is applied.
Clearing the list removes paths only; project files are never deleted. The clear
request is confirmed with a message box and is represented in the draft as a
pending boolean, so Cancel discards it.

## 7. Storage page

The Storage page is read-only except for one navigation action:

- **Location** shows the absolute `keymist.ini` path;
- **Status** shows `Writable` or `Read-only`;
- **Open Configuration Folder** opens the containing directory with
  `QDesktopServices::openUrl()` and reports a warning if the platform rejects the
  request.

The page does not allow the user to move the configuration file. That would
require a migration and is not implemented.

## 8. About page

The About page shows:

- application name and version;
- build type (Debug or Release);
- Git commit, when available;
- Qt runtime version;
- settings file path;
- copyright and license notice.

All values are supplied by `Application` through `SettingsDialogInfo`. The page
has no editable controls.

## 9. Draft model, dirty tracking, and validation

`SettingsDraft` captures a baseline when constructed:

- `restoreWindowGeometry`;
- `recentProjectsLimit`;
- the current recent-project count;
- the read-only flag;
- the clear-recent request.

The draft is dirty when its values differ from the baseline or when the
clear-recent request differs from its baseline. Widgets update the draft through
typed setters; the dialog then refreshes action state and feedback.

Validation is explicit and non-visual:

- the limit must be within `kMinRecentProjectsLimit..kMaxRecentProjectsLimit`;
- invalid drafts cannot be applied;
- the inline validation label shows the error on the Projects page;
- **Apply** and **OK** are disabled while the draft is invalid.

`resetToDefaults()` restores the documented defaults without writing anything.
`revert()` restores the last clean baseline. Neither method touches disk.

After a successful apply, the draft's baseline becomes the applied values and
the recent-project count is updated to reflect truncation or clearing. After a
failed apply, the draft remains dirty and the service keeps its previous values.

## 10. Apply, Cancel, OK, and Restore Defaults

| Action | Behavior |
| --- | --- |
| **Apply** | Validates the draft, persists it through `SettingsDraft::apply(gateway)` (delegating to the adapter's transactional `applySettings()`), updates the baseline, and keeps the dialog open. Disabled when clean, invalid, or read-only. |
| **OK** | Performs the same apply; closes only when the apply succeeds. If the draft is clean, it closes without writing. |
| **Cancel** | Discards the draft. If the draft is dirty, asks for confirmation first. |
| **Escape** | Same as Cancel. |
| **Window close** | Same as Cancel; unsaved changes are never discarded silently. |
| **Restore Defaults** | Replaces the draft with defaults and refreshes the widgets. Nothing is written until Apply or OK. Disabled in read-only mode. |

The dialog does not write on every keystroke. Closing the application does not
apply an open dialog; the dialog must be accepted first.

The gateway's `applySettings()` is transactional from the caller's point of
view:

1. validate the snapshot;
2. capture the previous in-memory values;
3. update the in-memory values and mark the service dirty;
4. write and synchronize the INI file;
5. on failure, restore the previous in-memory values, discard any cached
   `QSettings` values by reopening the file, and return the error.

The recent-projects list is cleared only when the write succeeds.

## 11. Read-only mode and persistence failures

The service becomes read-only when:

- no configuration directory can be resolved;
- the directory cannot be created;
- the settings file cannot be read or parsed;
- the stored schema version is newer than the supported version.

In read-only mode:

- an amber banner explains that changes cannot be saved;
- editable controls and **Restore Defaults** are disabled;
- **Apply** is disabled;
- **OK** closes the dialog without writing;
- the Storage page reports `Read-only`.

If a write fails during Apply or OK:

- a critical message box shows the error message and detail;
- the status line changes to `Could not save settings.`;
- the dialog stays open;
- the draft stays dirty;
- the service keeps its previous values.

## 12. Restart and effect timing

No setting currently requires a process restart.

- The recent-projects limit and clear-list request take effect immediately after
  a successful apply.
- **Restore window size and position on startup** is labeled as applying on the
  next start because it controls startup and shutdown behavior. The current
  window is not resized.
- The dialog does not claim that a setting takes effect immediately when it does
  not.

If a future setting requires a restart, the dialog must label it explicitly and
the documentation must state why.

## 13. Testing and manual verification

Non-visual tests cover the behavior that can be tested without a window:

- `tests/application/application_settings_test.cpp` (in the Qt-free
  `keymist_application_tests` target) covers `SettingsDraft` against a fake
  `ApplicationSettingsGateway`: baseline capture, dirty tracking, revert,
  defaults, validation, successful apply, clear-list behavior, read-only
  rejection, and a failed apply leaving the draft dirty and stored values
  unchanged;
- `tests/app/configuration/configuration_test.cpp` covers the concrete INI
  adapter's defaults, loading, five-key persistence, apply, rollback, read-only
  rejection, validation, recent-project truncation, and geometry byte storage;
- `tests/app/configuration/settings_draft_test.cpp` covers `SettingsDraft`
  paired with `ConfigurationService`;
- the CTest entry `keymist_architecture_boundaries` checks that Qt stays out of
  non-presentation targets, that `Qt6::Core` is private to
  `keymist_configuration`, and that `keymist_ui` does not link
  `keymist_configuration`.

Run them with:

```powershell
ctest --preset windows-msvc-debug -R Configuration --output-on-failure
```

```bash
ctest --preset linux-gcc-debug -R Configuration --output-on-failure
```

Manual verification on Windows with Qt 6.8.3 and MSVC covered:

- opening **File > Settings**;
- switching between all four pages;
- the dark palette and disabled action states;
- editing the limit and seeing `Unsaved changes.`;
- **OK** writing the new value to `keymist.ini`;
- **Cancel** leaving the stored value unchanged;
- the dialog closing cleanly after apply.

**Linux verification is not claimed.** The repository has Linux presets, but no
Linux toolchain or Qt installation was available in this environment. Widget
behavior was not exercised on Linux, and there is no automated widget-testing
infrastructure.

**After the gateway decoupling refactoring, Qt Widgets compilation and runtime
verification were also unavailable in the refactoring environment** because no
usable Qt 6 kit was installed; the cached build directories were configured
with `KEYMIST_BUILD_APP=OFF`. The Qt-dependent `SettingsDialog.cpp`,
`Application.cpp`, and configuration-adapter changes were reviewed manually but
must be compiled and manually exercised on a machine with Qt 6 before claiming
GUI verification for that revision.

## 14. Adding or changing a setting

Before adding a control:

1. Confirm that the behavior exists and is read by real code.
2. Decide whether the value is an application preference or project data.
3. Add a documented default and validation rule: constants and user-editable
   snapshot fields live in `ApplicationSettingsValues` /
   `keymist/application/ApplicationSettings.h`; storage-specific read-only
   metadata can stay in `ConfigurationService`.
4. Add the key, load, save, and typed accessors to `ConfigurationService`, and
   make sure read-only/whole-snapshot semantics match the gateway contract.
5. Extend `SettingsDraft` if the value is user-editable and needs dirty,
   validation, default, revert, or apply behavior.
6. Add the control to the correct page and connect it to the draft.
7. Update action state, validation, and any restart/effect label.
8. Add Qt-free tests with a fake gateway where practical, plus adapter tests
   for defaults, validation, apply, cancel, and persistence failure.
9. Update this document and
   [Application configuration](APPLICATION_CONFIGURATION.md).
10. Verify Debug and Release builds, the architecture boundary test, and the
    manual GUI flow.

Do not add an Appearance, Performance, or Autosave page until the corresponding
system exists. A settings page is not a substitute for implementing a feature.

## Related documentation

- [Application configuration](APPLICATION_CONFIGURATION.md) — the persisted
  settings model, INI backend, validation, and schema versioning.
- [Application lifecycle](APPLICATION_LIFECYCLE.md) — startup, shutdown, and
  geometry restore/save ordering.
- [Command system](COMMAND_SYSTEM.md) — command IDs, registry, contexts,
  availability, shortcuts, and Qt action integration.
- [Project structure](PROJECT_STRUCTURE.md) — target layout and module
  boundaries.
- [Error handling](ERROR_HANDLING.md) — `Result`, error codes, and reporting.
- [Logging system](LOGGING_SYSTEM.md) — levels and the `KEYMIST_LOG_*` macros.
- [Unit testing](../development/UNIT_TESTING.md) — GoogleTest and CTest.
