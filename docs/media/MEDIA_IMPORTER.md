# Media Importer

**Status:** implemented. Users can import one or more media files into an open
Keymist project through a native file dialog or the File > Import Media menu
command. Imported media becomes persistent project-owned media assets that
survive project save/load.

The Media Importer connects external media files to Keymist projects by
reusing the existing Media Backend Architecture, `ProbeService`, project
model, and serialization. It does not implement decoding, playback, preview,
timeline editing, or any other media processing pipeline.

## 1. Responsibilities

The Media Importer coordinates this workflow:

```text
User selects media files
       |
       v
Validate import request (project open, paths valid)
       |
       v
Detect duplicate source paths (skip or replace)
       |
       v
Probe each file through ProbeService (existing backend)
       |
       v
Convert probe results into MediaSource values
       |
       v
Create MediaAsset records in the MediaLibrary
       |
       v
Commit through ProjectSession::replaceProject()
       |
       v
Persist on project save; surface in Media Pool UI
```

The importer separates these concerns:

1. **File selection** — Qt file dialog in `MediaImportDialog`
2. **Inspection** — existing `ProbeService` + backend (`ffprobe` or native FFmpeg)
3. **Asset creation** — `MediaCatalog` + `MediaLibrary` via `MediaImportService`
4. **Persistence** — `ProjectSession::replaceProject()` + `keymist_project_io`
5. **UI display** — `MediaImportDialog` results + MainWindow menu integration

No single class mixes file-dialog logic, probing, persistence, and UI updates.

## 2. Import Service (`MediaImportService`)

`keymist::application::MediaImportService` lives in `keymist_application`
(Qt-independent). It owns no project or probe worker state; it borrows
`ProjectSession` and `ProbeService` from `ApplicationServices`.

### Two-phase import (single file)

1. `prepareImport()` / `prepareImportAsync()` — validates the request,
   probes the file, builds a validated `MediaSource`. Never mutates the
   project. The async form runs probing on a `ProbeService` worker thread
   and delivers the result through a callback.
2. `commitImport()` — runs on the session's owning thread. Checks the project
   and target bin still exist, adds source + asset to a copy of the document,
   publishes via `ProjectSession::replaceProject()`. Any failure leaves the
   project unchanged.

### Batch import

`importMediaBatch()` processes every path independently:

- Each file is probed and committed separately.
- One file's failure does not invalidate other files' successes.
- Duplicate paths within the same request are collapsed before probing.
- Duplicate source paths already in the catalog are skipped (or retried per
  `DuplicateHandling` policy).
- The aggregate result reports every file's outcome individually.

Result kinds per file: `Imported`, `AlreadyImported`, `Unsupported`,
`Invalid`, `PermissionDenied`, `ProbeFailed`, `Cancelled`.

### Request and result models

| Type | Purpose |
|------|---------|
| `ImportMediaRequest` | Single file: path, optional display name, optional bin |
| `PreparedMediaImport` | Validated, pre-commit plan (project/media/source/bin identities + source) |
| `ImportedMedia` | Committed result: media id, source id, bin id, metadata status |
| `MediaImportBatchRequest` | Multiple paths, recursion flag, duplicate policy, bin |
| `ImportedFileResult` | Per-file: path, result kind, identities, optional error |
| `MediaImportBatchResult` | Aggregate: per-file results + imported/skipped/failed counts |

## 3. Supported Media Categories

Support is determined by actual backend probing results, not file extensions.
The importer does not maintain its own format list. A file is importable when
the selected backend can probe it successfully.

Categories preserved from probe results:

- **Video** — width, height, exact rational frame rate, timebase, pixel
  format, aspect ratio, rotation, color information, stream index
- **Audio** — sample rate, channel count, channel layout, sample format,
  stream index, duration
- **Image** — dimensions, format, metadata where available
- **Subtitle** — stream index, codec, language, title

Missing metadata remains explicitly `std::nullopt`; the importer never
invents defaults.

## 4. Source File Handling (non-destructive)

Default behavior:

- References the original source file; never moves, renames, copies, or
  transcodes it
- Stores absolute and original paths in `MediaLocation`
- Records file size and modification time in `MediaFileIdentity` for future
  relinking
- Preserves original filename on `MediaSource`
- Marks availability as `Available` after a successful probe

The project stores a reference to the original media source. Importing does
not modify or delete any source file.

## 5. Duplicate Detection

Duplicate detection operates at three levels:

1. **Within a batch** — duplicate paths in `MediaImportBatchRequest::paths`
   are collapsed before probing; only one probe/commit occurs.
2. **Already in project** — `sourcePathAlreadyImported()` compares the
   candidate path against every source's current/original path in the
   `MediaCatalog`. With `DuplicateHandling::Skip`, the file is reported as
   `AlreadyImported` and not probed again.
3. **Commit-time** — `commitImport()` rejects `DuplicateMediaSource` if the
   same source identity is committed twice (defensive; caught earlier by
   pre-checks).

Batch imports handle both pre-existing duplicates and duplicates within the
same request.

## 6. Project Asset Integration

Each imported file becomes:

- A `MediaSource` in `MediaCatalog` (stable `MediaSourceId`, technical
  metadata from probing, file location, identity independent of timeline)
- A `MediaAsset` in `MediaLibrary` (stable `MediaId`, project-specific
  display name, bin membership, import timestamp, references source via
  `sourceId`)

Identity distinction:

| Concept | Identity | Purpose |
|---------|----------|---------|
| Physical media file | filesystem path | External, not owned by Keymist |
| Media source | `MediaSourceId` | Technical metadata, shared across project |
| Project media asset | `MediaId` | Project reference, display name, bin |
| Timeline clip | `ClipId` | Not created by import; future work |

Importing does **not** create timeline clips. Timeline editing is a separate
operation.

### Persistence

Imported assets survive:

1. Import → project is modified (dirty bit set)
2. `ProjectSession::save()` / `saveAs()` → serialized via `keymist_project_io`
3. Application close → project file on disk
4. Reopen → `ProjectSession::open()` restores document, media library intact

Backward compatibility with existing project files is preserved; no schema
migration is needed because the media library already existed.

## 7. Progress and Cancellation

- `ProbeService` provides bounded worker concurrency (default 2 workers) and
  per-file timeouts.
- `importMediaBatch()` is synchronous on the calling thread; the UI dialog
  runs it modally. For very large batches, the async
  `prepareImportAsync()` path remains available for future non-blocking UI.
- Cancellation between files is honored (zero timeout triggers batch
  cancellation).
- Partial success is preserved: files imported before cancellation remain in
  the project.
- No detached threads; no second scheduler.

## 8. UI Integration

### `MediaImportDialog` (`keymist::ui::MediaImportDialog`)

A modal Qt Widgets dialog in `keymist_ui`:

- "Add Files…" opens `QFileDialog` with media filters
- File list shows each candidate's path and pending status
- "Remove" deletes selected rows
- "Import" runs `importMediaBatch()` and shows per-file status (Imported,
  Already Imported, Unsupported, Invalid, Permission Denied, Probe Failed,
  Cancelled)
- Result summary dialog after completion
- Import button disabled when no project is open or no files selected

### Command and menu

- Command `media.import` ("Import Media…") registered in the command system
- Available on the File menu
- Handler opens `MediaImportDialog` with the active `ProjectSession` and
  `MediaImportService` from `ApplicationServices`

No drag-and-drop, context menu, or keyboard shortcut is added in this release
(they are future extension points).

## 9. Error Handling

All failures use Keymist's existing `core::errors::Error` / `ErrorCode`
system:

| Condition | Error Code |
|-----------|------------|
| No active project | `ResourceUnavailable` |
| Empty path | `InvalidArgument` |
| Missing file | `FileNotFound` |
| Not a regular file | `InvalidArgument` |
| Permission denied | `FileAccessDenied` |
| Backend failure | `MediaProbeBackendFailure` |
| Malformed JSON | `MediaProbeInvalidOutput` |
| Missing streams | `MediaProbeMissingMetadata` |
| No streams | `MediaProbeNoStreams` |
| Duplicate source | `DuplicateMediaSource` |
| Invalid project state | `InvalidProject` |

Errors are translated, never swallowed. Per-file batch results preserve
diagnostics.

## 10. Threading and Ownership

- `MediaImportService` borrows `ProjectSession` and `ProbeService`; both
  outlive it via `ApplicationServices`.
- `ProjectSession` is single-owner state (one thread at a time).
- `commitImport()` runs on the session's owning thread.
- `ProbeService` owns worker threads and cancellation; `MediaImportService`
  does not create threads.
- FFmpeg resources use existing `FfmpegRaii` wrappers (move-only, correct
  cleanup); no FFmpeg types cross public API boundaries.

## 11. CMake Dependency Structure

```
keymist_media
  +-- keymist_core (+ optional FFmpeg targets)

keymist_project
  +-- keymist_media, keymist_core

keymist_project_io
  +-- keymist_project, keymist_core

keymist_application
  +-- keymist_core, keymist_media, keymist_project, keymist_project_io

keymist_ui
  +-- keymist_application, keymist_commands, Qt6::Widgets
```

- `keymist_application` (and thus `MediaImportService`) is Qt-independent.
- `keymist_ui` contains the Qt dialog.
- FFmpeg linking is private to `keymist_media`; the importer never includes
  FFmpeg headers.
- FFmpeg-disabled builds remain fully functional (backend reports
  `BackendUnavailable`).

No circular dependencies; no new mandatory external dependencies.

## 12. Known Limitations

- Directory (recursive folder) import is not yet implemented; `recursive`
  flag exists on `MediaImportBatchRequest` but is not acted on.
- Drag-and-drop onto the Media Pool is not yet implemented.
- Async (non-modal) batch import UI is not yet implemented; the dialog runs
  `importMediaBatch()` synchronously.
- Smart bins, tags, favorites, and search/filtering are future work.
- Thumbnail, waveform, and preview generation are future work.
- The `MediaPool` panel itself is a future UI component; the dialog shows a
  result summary instead of updating a live pool view.

## 13. Future Extension Points

- Relinking missing media (preserved `MediaFileIdentity`: size, mtime,
  canonical path, optional fingerprint)
- Camera-card cloning and checksum backup
- XML/AAF/EDL timeline import
- Proxy generation and transcoding
- Ingest with media conversion
- Directory recursion and watched folders

## 14. Related Documents

- `docs/architecture/MEDIA_BACKEND_ARCHITECTURE.md` — backend contracts
- `docs/architecture/MEDIA_PROBING.md` — probe model and service
- `docs/media/FFMPEG_INTEGRATION.md` — native FFmpeg integration
- `docs/licensing/FFMPEG_POLICY.md` — FFmpeg licensing and redistribution
