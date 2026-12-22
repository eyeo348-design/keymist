# Project data model

This document describes the in-memory project model implemented by the
`keymist_project` library. It is a design and architecture reference, not a
promise that media import, relinking, or timeline editing exist. Those features
are listed explicitly under "Not implemented" where relevant.

Project persistence is implemented separately by the `keymist_project_io`
library. The domain model stays free of JSON and filesystem code; the file
format, version policy, safe save, and transactional load are described in
[Project serialization](PROJECT_SERIALIZATION.md).

The timeline placement, duration, marker, link-group, and timeline-validation
details are described separately in
[Timeline data model](TIMELINE_DATA_MODEL.md). This document covers the
surrounding project, media library, metadata, settings, and general validation
model.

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

The following are outside this module and are not implemented here:

- Project file format, serialization, deserialization, and schema migration.
  These live in `keymist_project_io`; see
  [Project serialization](PROJECT_SERIALIZATION.md). Autosave, recovery
  sessions, and backup management are not implemented anywhere.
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

`keymist_project` is a static library that depends on `keymist_core`,
`keymist_media` for source identity and technical metadata, and the shared
compile options.

```text
keymist_core
    ^
keymist_media
    ^
keymist_project        (Qt-free project and timeline data, no media I/O)
    ^
    |
future project loader, importer, timeline operations, editor, and UI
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
    Sequence *-- Marker : sequence markers
    Track *-- Clip
    Clip *-- Marker : clip markers

    MediaLibrary *-- MediaBin
    MediaLibrary *-- MediaAsset
    MediaCatalog *-- MediaSource

    MediaSource *-- MediaStream

    Clip --> MediaAsset : references by MediaId
    Clip --> LinkGroupId : optional link relationship
    MediaAsset --> MediaBin : belongs to one bin
    MediaAsset --> MediaSource : references by MediaSourceId
    MediaBin --> MediaBin : optional parent

    ProjectDocument --> ProjectId
    Sequence --> SequenceId
    Track --> TrackId
    Clip --> ClipId
    Marker --> MarkerId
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
| Marker | `MarkerId` |
| Link group | `LinkGroupId` (relationship key, not an owned object) |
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
  catalog, used by tests and by `keymist_project_io`. The full overload also
  adopts a sequence list and a complete media library so loaded identities are
  preserved.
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

`kProjectFormatVersion` is currently `1.0.0`. It is the version stored by the
project file format and checked by `keymist_project_io`; the constant by itself
does not define the schema. See
[Project serialization](PROJECT_SERIALIZATION.md).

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
- Sequence markers with stable `MarkerId`s.
- An optional user-defined end.

A project can contain multiple sequences with independent configurations. Track
order is explicit and independent of the track vector's position.

`addTrack()` rejects a duplicate track identity and a duplicate
`(type, order)` pair. `removeTrack()` rejects a track that still contains clips.
`setConfig()` changes the sequence format without touching clip times, and
`rename()` changes only the label.

`contentEnd()` is the latest clip end across all tracks and is never stored.
`explicitEnd()` is an optional user-defined end. `duration()` is the explicit
end when set, otherwise `contentEnd()`; the playback range is
`[0, duration())`. Content beyond an explicit end is preserved and reported by
validation. `addMarker()` and `removeMarker()` manage sequence markers without
changing clip data. Removing a sequence that still has markers or clips is
rejected so content is not discarded silently.

The complete timing, marker, gap, link-group, and overlap rules are in
[Timeline data model](TIMELINE_DATA_MODEL.md).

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

Every clip must match the track type. A video clip cannot be added to an audio
track, and an audio clip cannot be added to a video track.

Muting is meaningful only for audio tracks; a video track rejects `setMuted(true)`.
Enabled and locked states are editable through explicit methods.

Track identity survives renaming and reordering. Ordering is data, not an
accident of insertion order.

`contentEnd()` is the latest clip end on the track. `gaps()` derives the implicit
half-open intervals inside `[0, contentEnd())` that no clip covers. Gaps are not
stored objects; overlapping clips are treated as a union and disabled clips
still occupy their ranges.

## 11. Clips and the time model

A `Clip` is a non-destructive placement of source media on a track:

- Stable `ClipId`.
- Referenced `MediaId`.
- Exactly one `ClipType`: video or audio.
- `timelineStart`: the clip start on the sequence timeline.
- `sourceRange`: a half-open `[start, end)` range of source-local offset time.
- Optional `LinkGroupId` relationship.
- Optional display name; empty means "use the asset name".
- Enabled state.
- Clip markers in source-local coordinates.

All editing times use `types::TimeValue`, the exact 240 kHz editing-time tick
type. Ranges use `types::TimeRange`, which is half-open. Adjacent ranges
`[0, 10)` and `[10, 20)` do not overlap.

Important distinctions:

- `timelineStart` is sequence time, not a source timestamp.
- `sourceRange` is an offset range into the source, not an absolute media
  timestamp. The media layer remains responsible for mapping offsets to actual
  file timestamps, so a source is never assumed to start at zero.
- No speed, retiming, or frame-rate scaling is applied. Clip timeline duration is
  exactly `sourceRange.duration()`, and `timelineEnd()` is
  `timelineStart + sourceDuration()`.
- Clip times are not converted when a sequence configuration changes.
- An audio/video pair is two clips with independent `ClipId`s, optionally sharing
  a `LinkGroupId`. There is no combined A/V clip object.

`Clip::create()` rejects a nil clip or media identity, an unknown clip type, a
negative timeline start, an empty source range, a negative source-range start, a
nil link-group identity, and an invalid non-empty name. `withSourceRange()`
performs the same range checks. The model does not guess a source duration.

Same-track overlaps are permitted in memory but reported as `OverlappingClips`
warnings because trimming, transitions, and overwrite semantics are not
implemented. The model never silently moves or deletes an overlapping clip.

Clip markers use source-local positions and must be inside the source range when
added. A later trim may leave a marker outside the range; the marker is preserved
and validation reports `ClipMarkerOutOfRange`.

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
| `Fatal` | The object graph is structurally broken and cannot be trusted. | Duplicate identities (including markers), missing root bin, bin cycle, dangling media or source reference, asset in an unknown bin |
| `Error` | An object or relationship violates an invariant. | Invalid metadata, invalid sequence/track/clip, invalid media source, duplicate track order, source range beyond known duration, clip/track type mismatch, timeline overflow, clip marker outside its source range, invalid explicit end, same-track link duplicate |
| `Warning` | Recoverable information; structure remains valid. | Missing or unavailable media, unknown source metadata, overlapping clips, content beyond an explicit sequence end, incomplete or out-of-sync link group |

`ValidationReport::isValid()` is true when there are no fatal or error findings.
Warnings do not make a project invalid.

The checks cover:

- Project identity, metadata, and settings.
- Duplicate sequence, track, clip, marker, media asset, and bin identities.
- Duplicate media source identities in the project catalog.
- Bin root count, missing parents, and hierarchy cycles.
- Asset bin membership.
- Asset `MediaSourceId` references and media source validity.
- Clip media references, known-duration bounds, and the referenced source.
- Clip type compatibility with the owning track.
- Clip timeline range overflow.
- Duplicate track ordering within a type.
- Overlapping clips on a track.
- Sequence and clip markers, including clip markers outside a trimmed source range.
- Explicit sequence end validity and content beyond that end.
- Link-group identity, minimum membership, same-track duplication, and sync.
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
`ErrorCode::InvalidProject` is used on the serialization boundary when a document
cannot be written. Errors never log as a side effect of construction.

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

## 19. Serialization boundary

Serialization is separate from the domain types. The `keymist_project` library
contains no JSON, file, or schema code and no knowledge of project files.
`keymist_project_io` owns the format, the strict JSON reader/writer, safe save,
transactional load, and media path resolution. The full schema, version policy,
resource limits, and guarantees are in
[Project serialization](PROJECT_SERIALIZATION.md).

The model remains serializable without changing identities:

- All identities are stable values and are not derived from storage positions.
- Collections have explicit ownership and explicit ordering where it matters.
- Optional metadata is explicitly optional rather than encoded as zero.
- `kProjectFormatVersion` is the format version written and checked by
  `keymist_project_io`.

The loader constructs values through the full domain factories and preserves
`MediaId` and `MediaSourceId`. It does not turn missing optional metadata into
invented values, and `keymist_project_io` never uses display names as
identities. Saving does not update `modifiedAt`; the editor owns that decision.

## 20. Testing and verification

Tests live in `tests/project/` and link `keymist_project` and GoogleTest without
Qt, real media, a GPU, a network, or the wall clock. They use generated UUIDs and
in-memory objects only.

The suites cover:

- Name validation and enum string forms.
- Metadata creation and update rules.
- Media assets, source references, bin membership, and identity preservation.
- Bins, nesting, cycle rejection, and non-empty removal.
- Tracks, clip ownership, clip/track type compatibility, ordering, duplicate
  rejection, and state changes.
- Track content end and implicit gaps, including overlapping clips.
- Sequences and project document creation, lookup, effective duration, explicit
  end, marker ownership, and removal rules.
- Clip source in/out, timeline duration, clip markers, and link groups.
- Validation severities, missing media, unknown metadata, dangling media and
  source references, source-range bounds, overlap warnings, timeline overflow,
  marker bounds, link-group rules, content beyond an explicit end, and
  non-mutation.

The dedicated timeline suite is `tests/project/timeline_model_test.cpp`. The
timing, duration, gap, marker, link-group, and overlap rules are documented in
[Timeline data model](TIMELINE_DATA_MODEL.md).

Media source, catalog, and metadata behavior is tested separately in
`tests/media/` (`keymist_media_tests`). Those tests do not link the project
model or Qt.

Build and test commands are documented in `BUILDING.md`. Local Windows/MSVC
Debug and Release builds and CTest runs are the current verification path.
Linux/GCC/Clang and CI verification depend on the available toolchain and are
not claimed by this document.
