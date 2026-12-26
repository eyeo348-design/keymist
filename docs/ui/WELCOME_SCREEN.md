# Welcome Screen

**Status:** implemented. Keymist displays a welcome screen when launched
without an active project. It provides entry points for creating a new project,
opening an existing project, and reopening recent projects.

The Welcome Screen reuses existing application services and project workflows.
It does not introduce a competing project management or serialization system.

## 1. Responsibilities

The Welcome Screen provides:

- **New Project** — creates a project through the existing
  `ProjectSession::createNew()` workflow, with a name dialog.
- **Open Project** — opens a project through the existing
  `ProjectSession::open()` workflow via a native file picker.
- **Recent Projects** — lists recently opened projects persisted through the
  existing `ConfigurationService` recent-projects facility.
- **Preferences** — opens the application settings dialog.
- **Exit** — exits the application.

When a project is created or opened successfully, the main window appears and
the Welcome Screen is dismissed. If an operation fails, the user remains on the
Welcome Screen with an error message.

## 2. Application Startup Integration

The application lifecycle in `Application::run()` shows the Welcome Screen when
no project is active after startup completes. If the Welcome Screen is dismissed
without creating or opening a project, the application exits.

The main window is created during startup but remains hidden until a project is
active. This avoids an empty or confusing main window at startup.

## 3. Layout

```text
┌─────────────────────────────────────────────────────────┐
│ [Icon]  Keymist                                         │
│     Version 0.1.0                                       │
│                                                         │
│     Your creative workspace for audio and video editing.│
│                                                         │
│  ┌─────────────────────────────────────────────────┐   │
│  │ [Icon] New Project                              │   │
│  │ [Icon] Open Project…                          │   │
│  └─────────────────────────────────────────────────┘   │
│                                                         │
│  Recent Projects                                        │
│  ┌─────────────────────────────────────────────────┐   │
│  │ my-project.keymist     D:/projects/…/my-pro…    │   │
│  │ clip_v2.keymist        D:/projects/…/clip_v2…   │   │
│  └─────────────────────────────────────────────────┘   │
│                                                         │
│  [Preferences…]                                    [Exit Keymist]│
└─────────────────────────────────────────────────────────┘
```

### Empty state

When there are no recent projects, the list shows:

> "Your recent projects will appear here."

with New Project and Open Project actions above.

## 4. Recent Projects System

Recent projects are stored through the existing `ConfigurationService`, which
implements the `ApplicationSettingsGateway` contract. The list is persisted in
the application settings INI file.

### Behavior

- A project is added to the recent list after it is successfully opened.
- Reopening an already-listed project moves it to the front.
- Duplicate paths are not stored; the list is normalized on each addition.
- The list respects the configured limit (default 10, configurable 1–50).
- Removing an entry does not delete the project file.
- Clearing the list removes all entries without touching project files.
- Missing or deleted project files remain listed but show as unavailable when
  selected (the open operation reports the error).

### Storage limits

| Setting | Default | Range |
|---------|---------|-------|
| Recent projects limit | 10 | 1–50 |

## 5. Project Creation

New Project uses `ProjectSession::createNew()`. When a project with unsaved
changes is active, the user is prompted to save, discard, or cancel. A simple
name dialog prompts for the project name; the project is created unsaved and
registered as recent once saved.

## 6. Project Opening

Open Project uses `ProjectSession::open()`. The file picker filters for
`.keymist` project files. Invalid, unsupported, inaccessible, or corrupted
project files are reported through a dialog, and the user remains on the
Welcome Screen.

## 7. Commands and Navigation

| Command | ID | Shortcut | Status |
|---------|-----|----------|--------|
| New Project | `project.new` | Ctrl+N | Implemented |
| Open Project | `project.open` | Ctrl+O | Implemented |
| Welcome Screen | `application.welcome` | none | Implemented |

Menu entries are added to the File menu. The Welcome Screen actions and menu
actions call the same underlying `ApplicationCommandHost` operations.

## 8. Error Handling

All failures use Keymist's existing `core::errors::Error` / `ErrorCode`
system:

| Condition | Handling |
|-----------|----------|
| Project creation fails | Error dialog; user remains on Welcome Screen |
| Project open fails | Error dialog; user remains on Welcome Screen |
| Missing recent project | Open reports error; entry remains until removed |
| Corrupted settings | Settings service degrades gracefully (read-only) |
| No active project | Welcome Screen is shown at startup |

The Welcome Screen never deletes or overwrites a project file as a side effect
of removing a recent-project entry.

## 9. Accessibility and Usability

- Clear keyboard navigation with logical tab order
- Visible keyboard focus
- Accessible names and descriptions on buttons and list items
- Tooltips for non-obvious actions
- Readable text with the Keymist dark theme palette
- Tooltips and error messages
- New Project / Open Project are primary, prominent actions

## 10. Performance and Resource Usage

- Startup overhead is minimal; the Welcome Screen is a lightweight Qt dialog
- No disk scanning for projects; only persisted recent entries are loaded
- No thumbnail generation or background processes
- No large images loaded unnecessarily

## 11. Known Limitations

- The Welcome Screen UI could not be compiled or executed locally because Qt
  development dependencies are not installed in this environment. It follows the
  existing `SettingsDialog` and `MediaImportDialog` patterns.
- Drag-and-drop of project files is not implemented.
- Returning to the Welcome Screen from the main application while a project is
  active is not implemented (documented as a future extension point).
- Project type / resolution / frame rate configuration at creation time is not
  implemented; the project uses existing defaults.

## 12. Related Documents

- `docs/architecture/PROJECT_DATA_MODEL.md` — project document model
- `docs/architecture/PROJECT_SERIALIZATION.md` — project file format
