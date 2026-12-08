# Project data model

This document describes the in-memory project model implemented by the
`keymist_project` library. It is a design and architecture reference, not a
promise that project files, media import, relinking, or timeline editing exist.
Those features are listed explicitly under "Not implemented" where relevant.

## 1. Purpose and scope

The project model is the domain representation of one open Keymist project. It
owns the project identity, descriptive metadata, project-level settings,
sequences, tracks, clips, media assets, and the media bin hierarchy.

The model is deliberately in-memory only. It records what the editor knows about
a project and provides small, explicit operations for changing that data. It
does not load or save project files, inspect media files, decode media, render a
timeline, or display anything.

Keymist 0.1 prioritizes a small, understandable model over an extensible editing
framework. Types are concrete values, ownership is direct, and there are no
registries, observers, or plugin points without a current use.

## 2. Non-goals

The following are outside this module and are not implemented:

- Project file format, serialization, deserialization, schema migration, and
  autosave.
- Media import, probing, thumbnail generation, decoding, playback, and relinking
  UI or filesystem scanning.
- Timeline editing operations such as trimming, splitting, ripple edits, and
  drag-and-drop.
- Undo/redo, dirty tracking, event buses, and observer frameworks.
- Effects, keyframes, transitions, mixing, compositing, rendering, and export.
- Cloud synchronization, collaboration, and background job scheduling.

Keeping these out of the domain avoids coupling an unbuilt feature to a model
that is still changing.

## 3. Module and dependency boundaries

`keymist_project` is a static library that depends only on `keymist_core` and
the shared compile options.

```text
keymist_core
    ^
    |
keymist_project        (Qt-free, no UI, no media I/O)
    ^
    |
future project loader, importer, timeline editor, and UI
```

The module does not include Qt headers, FFmpeg, platform media APIs, or any
widget/rendering code. `keymist_core` remains the owner of identifiers, exact
time values, time ranges, UUIDs, frame rates, video formats, and
`video::SequenceConfig`. The project model reuses those types instead of
redefining them.

## 4. Ownership model and object graph

A `ProjectDocument` owns everything in the project. Sequences own their tracks;
tracks own their clips; the media library owns bins and media assets. The
document also owns a `MediaCatalog` of media sources. A project media asset
references a source by `MediaSourceId`; it does not own or copy the source's
technical metadata.

```mermaid
classDiagram
    ProjectDocument *-- ProjectMetadata
    ProjectDocument *-- ProjectSettings
    ProjectDocument *-- MediaLibrary
    ProjectDocument *-- MediaCatalog
    ProjectDocument *-- Sequence

    Sequence *-- Track
    Track *-- Clip

    MediaLibrary *-- MediaBin
    MediaLibrary *-- MediaAsset
    MediaCatalog *-- MediaSource

    MediaSource *-- MediaStream

    Clip --> MediaAsset : references by MediaId
    MediaAsset --> MediaBin : belongs to one bin
    MediaAsset --> MediaSource : references by MediaSourceId
    MediaBin --> MediaBin : optional parent

    ProjectDocument --> ProjectId
    Sequence --> SequenceId
    Track --> TrackId
    Clip --> ClipId
    MediaAsset --> MediaId
    MediaBin --> MediaBinId
    MediaSource --> MediaSourceId
```

`Clip` references `MediaAsset` by `MediaId`, not by pointer. `MediaAsset`
references its bin by `MediaBinId` and its technical media source by
`MediaSourceId`. `MediaBin` stores an optional parent link. These references are
values, so copying a document or moving a vector does not invalidate them.

There are no raw owning pointers, no cycles through ownership, no global
singletons, and no `shared_ptr` in the model. A clip referring to a sequence
from another project is therefore not a valid cross-link: the identifier is
checked against the owning document's media library during validation, and an
unknown identifier is reported as a dangling reference. An asset whose
`MediaSourceId` is absent from the project's media catalog is likewise reported
as a dangling `UnknownMediaSourceReference`.

## 5. Stable identity

Every project-owned object has an RFC 9562 UUID-backed strong identifier from
`keymist/core/types/Ids.h`:

| Object | Identifier |
| --- | --- |
| Project | `ProjectId` |
| Sequence | `SequenceId` |
| Track | `TrackId` |
| Clip | `ClipId` |
| Media asset | `MediaId` |
| Media bin | `MediaBinId` |
| Media source | `MediaSourceId` (owned by the media module, stored in `MediaCatalog`) |

A `MediaBinId` was added to the existing project identifier set for this module.
`MediaSourceId` is a shared core identifier added for the media model. All other
identifiers already existed and are reused unchanged.

Identities are generated when an object is created and are never derived from a
filename, display name, bin path, track order, or vector position. Renaming a
project, sequence, track, asset, or bin preserves identity. Moving an asset
between bins preserves `MediaId`. Relinking or moving a media source preserves
`MediaSourceId`; `MediaId` remains the project asset's own identity.

Display names are labels. Duplicate names are allowed. A nil identifier is the
invalid state and is rejected by factories.

## 6. Project document

`ProjectDocument` is the root value:

```cpp
types::ProjectId id;
ProjectMetadata metadata;
ProjectSettings settings;
std::vector<Sequence> sequences;
MediaLibrary mediaLibrary;
keymist::media::MediaCatalog mediaCatalog;
```

It provides:

- `createEmpty()` for a new project with a generated identity, default metadata,
  default settings, an empty root media bin, and an empty media catalog.
- `create()` for explicit identity, metadata, settings, and an optional media
  catalog, used by tests and future loaders.
- `addSequence()`, `removeSequence()`, and `findSequence()`.
- `setMetadata()` and `setSettings()`.
- Access to the media library for bin and asset operations.
- Access to the media catalog for source lookup, relinking, availability, and
  metadata updates.

The document stores no active or selected sequence. That is an application/UI
concern and must not leak into the domain model.

The document stores no dirty flag and no undo history. A future editor session
can keep those outside the domain and decide when a change matters.

Removing a sequence that still contains clips is rejected so data is not
silently discarded. The caller must remove the clips explicitly first.

## 7. Project metadata

`ProjectMetadata` holds descriptive project information:

- Display name.
- Creation and last-modified wall-clock times.
- Application version that wrote the project.
- Project format version.
- Optional description and author.

Wall-clock timestamps are metadata only. They are not editing time, not media
timestamps, and never identities. `TimeValue` remains the only editing-time
representation.

`kProjectFormatVersion` is currently `1.0.0`. It exists so a future loader can
recognize the document version. No loader or writer is implemented, and the
constant does not by itself define a file format.

`modifiedAt` cannot precede `createdAt`. Update methods return a new value or an
error instead of mutating through hidden setters.

## 8. Project, sequence, and application settings

The three settings scopes are kept distinct:

| Scope | Owner | Current content |
| --- | --- | --- |
| Application | `keymist_configuration` (Qt `QSettings`) | Window/application preferences; outside the domain |
| Project | `ProjectSettings` | Default sequence configuration for new sequences |
| Sequence | `video::SequenceConfig` | Resolution, frame rate, scan, pixel aspect ratio, colorimetry |

`ProjectSettings` deliberately contains only the default sequence
configuration for Keymist 0.1. A new sequence uses that default unless an
explicit configuration is supplied. Each sequence then stores its own
`SequenceConfig` and can differ from the project default.

Changing a sequence configuration does not rescale, reinterpret, or migrate
existing clip times. Any future migration policy must be explicit.

## 9. Sequences

A `Sequence` owns:

- A stable `SequenceId`.
- A display name.
- Its own `video::SequenceConfig`.
- A collection of tracks.

A project can contain multiple sequences with independent configurations. Track
order is explicit and independent of the track vector's position.

`addTrack()` rejects a duplicate track identity and a duplicate
`(type, order)` pair. `removeTrack()` rejects a track that still contains clips.
`setConfig()` changes the sequence format without touching clip times, and
`rename()` changes only the label.

## 10. Tracks

A `Track` belongs to exactly one sequence and has:

- A stable `TrackId`.
- A display name.
- A type: video or audio.
- An explicit non-negative `order` value within its type.
- Enabled, locked, and muted states.
- A collection of clips.

Video and audio tracks form separate stacks, so a video track and an audio track
may both use order `0`. Two tracks of the same type may not share an order.

Muting is meaningful only for audio tracks; a video track rejects `setMuted(true)`.
Enabled and locked states are editable through explicit methods.

Track identity survives renaming and reordering. Ordering is data, not an
accident of insertion order.

## 11. Clips and the time model

A `Clip` is a non-destructive placement of source media on a track:

- Stable `ClipId`.
- Referenced `MediaId`.
- `timelineStart`: the clip start on the sequence timeline.
- `sourceRange`: a half-open `[start, end)` range of source-local offset time.
- Optional display name; empty means "use the asset name".
- Enabled state.

All editing times use `types::TimeValue`, the exact 240 kHz editing-time tick
type. Ranges use `types::TimeRange`, which is half-open. Adjacent ranges
`[0, 10)` and `[10, 20)` do not overlap.

Important distinctions:

- `timelineStart` is sequence time, not a source timestamp.
- `sourceRange` is an offset range into the source, not an absolute media
  timestamp. The media layer remains responsible for mapping offsets to actual
  file timestamps, so a source is never assumed to start at zero.
- No speed, retiming, or frame-rate scaling is applied. Clip timeline duration is
  exactly `sourceRange.duration()`.
- Clip times are not converted when a sequence configuration changes.

`Clip::create()` rejects a nil clip or media identity, a negative timeline start,
an empty source range, and a negative source-range start. `setSourceRange()`
performs the same range checks. The model does not guess a source duration.

## 12. Media assets and source references

A `MediaAsset` is the project's logical relationship with a media source:

- Stable `MediaId` for the asset itself.
- Owning `MediaBinId`.
- `MediaSourceId` referencing a source in the project's `MediaCatalog`.
- Project display name.
- Import wall-clock time.

The asset does not store the original filename, paths, availability, duration,
format, codecs, streams, resolution, frame rate, sample rate, channel layout, or
image metadata. Those are authoritative properties of
`keymist::media::MediaSource` and are reached through
`project.mediaCatalog().findSource(asset.sourceId())`.

This separation prevents the project model from growing a second, partial media
model. A project display name may differ from the source's original filename and
from the file's current path. Source metadata stays separate from
`video::SequenceConfig`; importing a 60 fps source into a 30 fps sequence does
not rewrite either value.

The project does not duplicate media contents. Removing an asset removes only
the project reference and never deletes the media source record or the source
file.

## 13. Media availability and relinking preparation

Availability belongs to the media source, not to the project asset.
`keymist::media::MediaAvailability` is explicit metadata:

| Value | Meaning |
| --- | --- |
| `Unknown` | No availability decision has been made. |
| `Unverified` | A path is known but has not been inspected, including after relink. |
| `Available` | The source is known to be usable. |
| `Missing` | The source is known to be absent. |
| `Offline` | The source is on unavailable storage. |
| `Unreadable` | The source exists but cannot be read. |
| `Unsupported` | The format is unsupported by the application. |

The model never checks the filesystem. A missing file does not delete the asset,
the source record, or unrelated clips, bins, or sequences. Project validation
reports `MediaFileMissing` as a warning. Other attention states are reported as
`MediaFileUnavailable`.

`MediaCatalog::relinkSource()` and `MediaSource::relinked()` update the source's
current path, preserve the original path, source identity, and detected metadata,
and set availability to `Unverified`. `MediaCatalog::setSourceAvailability()`
changes availability without touching the path. `MediaLibrary` no longer owns
relinking or availability operations. This is preparation for a future
relinking workflow; no relinking UI, search, or file scanning exists.

## 14. Media bins and folder hierarchy

The media library has exactly one root bin and any number of nested child bins.
`MediaBin` stores an identity, a display name, and an optional parent identity.
Asset membership is stored on the asset, so an asset cannot belong to two bins.

Operations:

- `addBin()` adds a child below an existing bin. Top-level folders are added
  below `rootBinId()`.
- `removeBin()` rejects the root and any bin that still contains child bins or
  assets.
- `moveBin()` rejects missing parents and moves that would make a bin its own
  ancestor.
- `addAsset()`, `removeAsset()`, `renameAsset()`, and `moveAsset()`.
  Relinking and availability are `MediaCatalog` operations on the referenced
  source, not `MediaLibrary` operations.

Keymist 0.1 uses single-bin membership. Multi-bin membership would complicate
ownership and deletion for no current requirement.

## 15. Validation model and severities

`validateProject()` is a pure, read-only function that returns a
`ValidationReport`. It never repairs or silently mutates the document.

Findings have one of three severities:

| Severity | Meaning | Examples |
| --- | --- | --- |
| `Fatal` | The object graph is structurally broken and cannot be trusted. | Duplicate identities, missing root bin, bin cycle, dangling media or source reference, asset in an unknown bin |
| `Error` | An object or value violates its own invariants. | Invalid metadata, invalid sequence/track/clip, invalid media source, duplicate track order, source range beyond known duration |
| `Warning` | Recoverable information; structure remains valid. | Missing or unavailable media, unknown source metadata, overlapping clips |

`ValidationReport::isValid()` is true when there are no fatal or error findings.
Warnings do not make a project invalid.

The checks cover:

- Project identity, metadata, and settings.
- Duplicate sequence, track, clip, media asset, and bin identities.
- Duplicate media source identities in the project catalog.
- Bin root count, missing parents, and hierarchy cycles.
- Asset bin membership.
- Asset `MediaSourceId` references and media source validity.
- Clip media references, known-duration bounds, and the referenced source.
- Duplicate track ordering within a type.
- Overlapping clips on a track.
- Missing or unavailable media and incomplete metadata.

Validation is deterministic and independent of the filesystem, clock, network,
and GPU. A clip that references media from another project is reported as
`UnknownMediaReference`, because only the owning document's library is in scope.
An asset whose source is not in the project catalog is reported as
`UnknownMediaSourceReference`.

## 16. Error handling

Creation and update methods return `core::errors::Result<T>` or
`core::errors::Result<void>`. Expected failures do not throw. `Result::value()`
on a failed result still throws `BadResultAccess`, as designed by Core.

The project module uses the existing error codes, normally
`ErrorCode::InvalidArgument`, with the `"project"` module tag and a detail string.
`ErrorCode::InvalidProject` remains available for a future loader. Errors never
log as a side effect of construction.

Validation findings are not exceptions and are not errors returned from
mutating calls; they are descriptive findings about an existing document.

## 17. Threading and concurrency policy

The project document is a mutable value intended to be owned by one thread at a
time, normally the application's editing thread. It has no internal locks, no
global state, and no thread-affine Qt objects.

- Concurrent reads are safe only when no thread is mutating the project.
- A thread that needs to mutate must own the document or hold the application's
  external synchronization.
- Validation is read-only, but it is only safe concurrently with other reads.
- No background thread may mutate project objects directly.

This keeps the domain simple and avoids hidden lock ordering or data races. If
future import or analysis needs parallelism, it should copy the inputs it needs,
do the work off-thread, and return a value to the owning thread for insertion.

## 18. Future background media analysis

Media analysis is not implemented. When it is added, the intended boundary is:

1. The editing thread copies the source identity, current path, and any existing
   metadata needed for comparison into a work request.
2. A background worker probes the file without holding project or catalog
   pointers.
3. The worker produces a `keymist::media::MediaSourceUpdate` containing only the
   properties it actually established.
4. The owning thread applies the update through
   `MediaCatalog::updateSource()`, preserving `MediaSourceId` and the project
   asset's `MediaId`. Availability is updated separately through
   `MediaCatalog::setSourceAvailability()`.

The domain does not start threads, own a thread pool, or expose futures. A future
module can use the existing logging and error systems to report failures.

## 19. Serialization boundary and future file format

Serialization is separate from the domain types. No project save or load engine,
file format, schema, or migration is implemented.

The model is designed to be serializable later without changing identities:

- All identities are stable values and are not derived from storage positions.
- Collections have explicit ownership and explicit ordering where it matters.
- Optional metadata is explicitly optional rather than encoded as zero.
- `kProjectFormatVersion` is available for a future loader.

A future loader must construct values through the existing factories or an
explicit load path and must preserve `MediaId` and `MediaSourceId` when
relinking. It must not turn missing optional metadata into invented values. A
future writer must not use display names as identities.

## 20. Testing and verification

Tests live in `tests/project/` and link `keymist_project` and GoogleTest without
Qt, real media, a GPU, a network, or the wall clock. They use generated UUIDs and
in-memory objects only.

The suites cover:

- Name validation and enum string forms.
- Metadata creation and update rules.
- Media assets, source references, bin membership, and identity preservation.
- Bins, nesting, cycle rejection, and non-empty removal.
- Tracks, clip ownership, ordering, duplicate rejection, and state changes.
- Sequences and project document creation, lookup, and removal rules.
- Validation severities, missing media, unknown metadata, dangling media and
  source references, source-range bounds, overlap warnings, and non-mutation.

Media source, catalog, and metadata behavior is tested separately in
`tests/media/` (`keymist_media_tests`). Those tests do not link the project
model or Qt.

Build and test commands are documented in `BUILDING.md`. Local Windows/MSVC
Debug and Release builds and CTest runs are the current verification path.
Linux/GCC/Clang and CI verification depend on the available toolchain and are
not claimed by this document.
