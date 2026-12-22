# Timeline data model

This document describes the persistent timeline data model implemented by the
Qt-independent `keymist_project` library. It is an extension of the existing
`Sequence`, `Track`, and `Clip` values, not a second timeline model. It defines
placement, timing, gaps, duration, markers, link groups, and read-only
validation.

Editing operations, undo/redo, timeline UI, rendering, playback, decoding,
effects, transitions, keyframes, and snapping are deliberately not implemented.
The timeline data itself is persisted by `keymist_project_io`; see
[Project serialization](PROJECT_SERIALIZATION.md). Autosave, schema migration,
and export are not implemented. See "Not implemented" for the exact boundary.

## 1. Scope and boundary

The timeline data model answers what a timeline *contains*:

- Which sequences, tracks, and clips exist.
- Where each clip starts on its sequence timeline.
- Which half-open source range a clip uses.
- Which clips are video and which are audio.
- Which audio and video clips belong to an optional link group.
- Which sequence and clip markers exist.
- What the effective sequence duration is.
- Which structural problems a read-only validator can prove.

It does not answer how an editor changes those values. Trimming, splitting,
ripple edits, track reordering, link creation, drag-and-drop, and undo are future
editing operations. The model is data, not a command system.

The timeline model lives in `keymist_project` because the existing `Sequence`,
`Track`, and `Clip` already own the timeline graph and project media references.
`src/timeline` remains reserved for a future editing/operation layer, not for a
duplicate data model. The dependency direction is unchanged:

```text
keymist_core
    ^
keymist_media
    ^
keymist_project       (project document, timeline data, validation)
    ^
future editor, timeline operations, UI, and loader
```

The timeline types include no Qt, decoding, playback, rendering, filesystem, or
UI dependency. All timeline time is exact and integer-based.

## 2. Time model

### 2.1 Exact editing time

Timeline and source positions use `keymist::core::types::TimeValue`, an exact
signed 64-bit count of 1/240000-second ticks. No floating-point seconds are
stored or used as authoritative timeline time.

`TimeRange` is half-open `[start, end)`. Adjacent ranges `[0, 10)` and `[10, 20)`
do not overlap. An empty range contains no instants and its duration is zero.

### 2.2 Timeline time versus source time

The two coordinate spaces are deliberately separate:

| Coordinate | Meaning | Used by |
| --- | --- | --- |
| Timeline time | Position on a sequence timeline, starting at zero | `Clip::timelineStart()`, `Clip::timelineEnd()`, sequence markers |
| Source time | Offset inside the referenced media source, not an absolute file timestamp | `Clip::sourceRange()`, clip markers |

A source is never assumed to begin at zero. The media layer remains responsible
for mapping a source-local offset to an actual file timestamp. A clip's
`sourceRange` is a source-local editing-time range, not an absolute media
timestamp.

Clip markers use source coordinates so they move with the clip and survive
timeline edits. Sequence markers use timeline coordinates. The model never
silently converts one into the other.

### 2.3 Clip duration

Speed, retiming, reverse playback, and time remapping are not implemented.
Therefore a clip's timeline duration is exactly its source duration:

```text
sourceDuration = sourceRange.end() - sourceRange.start()
timelineEnd    = timelineStart + sourceDuration
```

The half-open timeline range is `[timelineStart, timelineEnd)`. A clip has no
separate stored timeline duration, so the two values cannot disagree.

### 2.4 Sequence duration

There is no stored "last clip end" field. The values are derived as follows:

| Value | Definition | Persisted? |
| --- | --- | --- |
| Last clip end / content end | Latest `Clip::timelineEnd()` across all tracks | No; `Sequence::contentEnd()` |
| User-defined end | Optional explicit sequence end | Yes; `Sequence::explicitEnd()` |
| Effective duration | `explicitEnd` when set, otherwise `contentEnd` | Derived; `Sequence::duration()` |
| Playback range | `[0, duration())` | Derived, not stored separately |

`contentEnd()` includes clips on disabled tracks and disabled clips. Enabled
state affects playback intent, not whether a clip occupies timeline space.

An explicit end may be longer than the content (a deliberate tail) or shorter
than the content. When it is shorter, clips beyond the end are preserved, not
deleted or rewritten, and validation reports `ContentBeyondSequenceEnd` as a
warning. The effective duration is still the explicit end; the playback range is
`[0, duration())`.

The project does not store a separate playback in/out range, zoom, scroll,
playhead, selection, or timeline view state. Those are editor interaction state.

## 3. Ownership and identity

```mermaid
classDiagram
    ProjectDocument *-- Sequence
    Sequence *-- Track
    Sequence *-- Marker : sequence markers
    Track *-- Clip
    Clip *-- Marker : clip markers

    Clip --> MediaAsset : MediaId
    Clip --> LinkGroupId : optional relationship
    Sequence --> SequenceId
    Track --> TrackId
    Clip --> ClipId
    Marker --> MarkerId
```

- `ProjectDocument` owns sequences.
- `Sequence` owns tracks and sequence markers.
- `Track` owns clips.
- `Clip` owns clip markers.
- A link group is represented only by an optional `LinkGroupId` on clips. There
  is no owning `LinkGroup` object to keep in sync.
- `Clip` references project media by `MediaId`, not by pointer or a copied
  metadata model.

Every sequence, track, clip, and marker has a UUID-backed strong identifier:
`SequenceId`, `TrackId`, `ClipId`, and `MarkerId`. `LinkGroupId` is a strong
identifier used as a relationship key, not as an object identity with its own
stored object.

Identity is stable across renaming, moving, trimming, and marker changes. It is
never derived from a display name, vector position, track order, marker
position, or media filename.

## 4. Clips

A clip is one non-destructive placement of source media with exactly one media
role:

```cpp
ClipId id;
MediaId mediaId;
ClipType type;                 // Video or Audio
TimeValue timelineStart;       // timeline time
TimeRange sourceRange;         // source-local half-open [in, out)
std::optional<LinkGroupId> linkGroup;
std::string name;              // empty means use the asset name
bool enabled;
std::vector<Marker> markers;   // source-local positions
```

`ClipType` must match the owning track type. A video clip cannot be added to an
audio track, and an audio clip cannot be added to a video track. A media source
may contain both video and audio streams; a linked pair is represented as two
clips with independent `ClipId`s, one of each kind.

`Clip::create()` rejects:

- A nil `ClipId` or `MediaId`.
- An unknown `ClipType`.
- A negative timeline start.
- An empty source range.
- A negative source-range start.
- A nil link-group identity.
- An invalid non-empty name.

`sourceIn()`, `sourceOut()`, and `sourceDuration()` are explicit aliases for the
half-open source range. `timelineEnd()` derives the half-open timeline end.

## 5. Tracks

A track belongs to exactly one sequence:

- Stable `TrackId`.
- Display name.
- `TrackType::Video` or `TrackType::Audio`.
- Explicit non-negative `order` within its type.
- Enabled, locked, and muted state.
- Owned clips.

Video and audio tracks form separate stacks, so a video track and an audio track
may share order `0`. Two tracks of the same type may not share an order.
Insertion position in the track vector is storage order, not display order.

Muting is meaningful only for audio tracks. A video track rejects
`setMuted(true)`. Enabled and locked states do not delete or disable data.

### 5.1 Gaps

Gaps are implicit, not stored objects. A track gap is a half-open interval inside
`[0, contentEnd())` that no clip covers:

```cpp
std::vector<TimeRange> Track::gaps() const;
```

Gaps are computed from the union of clip timeline ranges. Overlapping clips do
not create a gap. Disabled clips still occupy their ranges. There is no trailing
gap after `contentEnd()`. A leading gap `[0, firstClipStart)` is possible.

Gap computation is deterministic and does not mutate the track.

## 6. Sequences

A sequence owns:

- Stable `SequenceId`.
- Display name.
- `video::SequenceConfig`.
- Tracks.
- Sequence markers.
- Optional explicit end.

The sequence does not own a playhead, selection, zoom, scroll offset, drag
preview, active tool, or undo history.

### 6.1 Same-track overlap policy

The model permits clips on the same track to overlap in memory, but a
well-formed edited timeline is expected to use non-overlapping ranges. Because
transitions, stacked compositing, and overwrite/insert semantics are not
implemented, the model does not silently trim, merge, reorder, or delete
overlapping clips.

Validation reports `OverlappingClips` as a warning. Overlap does not make the
document structurally invalid, but it is ambiguous for future rendering and
playback and should be resolved before those layers are added. Adjacent
half-open ranges are not overlaps.

## 7. Markers

A marker is a labeled point with a stable `MarkerId` and an exact position. An
empty name means the marker is unlabeled.

### 7.1 Sequence markers

Sequence markers use timeline coordinates. Their position must be non-negative.
They are persistent timeline content and are not playhead or selection state.
Sequence markers may exist beyond the current effective duration; this is
intentional for planning and is not currently reported as an issue.

### 7.2 Clip markers

Clip markers use source-local coordinates in the same space as
`Clip::sourceRange()`. `Clip::withAddedMarker()` requires the marker position to
be inside the clip's current half-open source range.

A later `withSourceRange()` trim may leave an existing clip marker outside the
new range. The model preserves that marker rather than deleting or silently
moving it; validation reports `ClipMarkerOutOfRange` as an error.

Marker identity is unique within its owner: within one sequence's marker
collection or within one clip's marker collection. Marker IDs in different
owners need not be globally coordinated, although generated UUIDs are globally
unique in practice.

## 8. Link groups

A link group is an optional relationship among two or more clips, typically a
video clip and its audio clip. The clips keep independent `ClipId`s, source
ranges, types, and tracks. The relationship is represented by a shared optional
`LinkGroupId`; there is no separate group object or ownership edge.

Defined rules:

- A present `LinkGroupId` must not be nil.
- A group must contain at least two clips. A single-member group is a warning.
- A group must not contain more than one clip on the same track. That is an error.
- Linked clips are expected to share the same timeline start and duration.
  A mismatch is a warning, not an automatic edit.
- A group may span video and audio tracks. A group is not required to contain
  both kinds, because the model cannot know every future linking use.
- Link groups do not synchronize edits automatically. Creating, breaking, and
  maintaining links are future editing operations.

Validation is deterministic and does not mutate the clips to restore sync.

## 9. Validation

`validateProject()` remains pure, read-only, deterministic, and independent of
the filesystem, clock, network, and GPU. It never repairs a document.

### 9.1 Severity model

| Severity | Meaning | Timeline examples |
| --- | --- | --- |
| `Fatal` | The object graph cannot be trusted | Duplicate sequence, track, clip, or marker identity; dangling media reference |
| `Error` | An object or relationship violates an invariant | Clip/track type mismatch, timeline range overflow, clip marker outside its source range, invalid explicit end, same-track link duplicate |
| `Warning` | Recoverable or ambiguous content | Overlapping clips, content beyond explicit end, incomplete link group, linked clips out of sync, missing media, unknown metadata |

`ValidationReport::isValid()` is true when there are no fatal or error findings.
Warnings do not make a project invalid.

### 9.2 Timeline checks

The validator checks:

- Sequence, track, clip, and marker identities are not nil.
- Duplicate sequence, track, clip, and marker identities.
- Track type is known and `(type, order)` pairs are unique.
- Clip type matches its owning track.
- Clip source ranges are valid and do not exceed a known source duration.
- Clip timeline ranges do not overflow the 64-bit editing-time limit.
- Clips on one track do not overlap, or are reported as warnings if they do.
- Clip and sequence markers are valid and uniquely identified per owner.
- Clip markers stay inside their clip's source range.
- The explicit sequence end is non-negative and not before existing content.
- Link-group identities are valid, contain at least two members, do not place
  two members on one track, and keep linked clips synchronized.

### 9.3 Timeline validation codes

New codes in this extension:

| Code | Severity |
| --- | --- |
| `IncompatibleClipType` | Error |
| `TimelineRangeOverflow` | Error |
| `InvalidMarker` | Error |
| `DuplicateMarkerId` | Fatal |
| `ClipMarkerOutOfRange` | Error |
| `InvalidSequenceEnd` | Error |
| `ContentBeyondSequenceEnd` | Warning |
| `InvalidLinkGroup` | Error |
| `LinkGroupDuplicateTrack` | Error |
| `IncompleteLinkGroup` | Warning |
| `LinkedClipsOutOfSync` | Warning |

Existing codes such as `DuplicateTrackOrder`, `SourceRangeExceedsDuration`, and
`OverlappingClips` remain in use.

## 10. Separation from editor state

Persistent timeline content is separate from editor interaction and presentation
state. The model stores sequences, tracks, clips, markers, explicit end, and link
relationships. It does not store:

- Playhead position, selection, or active sequence.
- Zoom, scroll, viewport, or track heights.
- Drag previews, snap indicators, or in-progress edits.
- Undo/redo stacks, dirty flags, or command history.
- Current tool mode, panel layout, or UI focus.
- Rendered frames, decoded samples, or playback buffers.

A future editor session owns those values and applies explicit operations to the
domain model.

## 11. Not implemented

The following are outside this model:

- Editing operations: trim, split, move, ripple, roll, slip, slide, overwrite,
  insert, track reorder, link/unlink commands.
- Undo/redo, transactions, command framework, and dirty tracking.
- Timeline UI, waveforms, thumbnails, snapping, and drag-and-drop.
- Rendering, compositing, playback, decoding, and audio mixing.
- Effects, transitions, keyframes, speed changes, reverse playback, and time
  remapping.
- Nested sequences and sequence-as-source clips.
- Autosave, schema migration, and export. The timeline values themselves are
  persisted by `keymist_project_io`; editing operations are not.
- Real-media tests. Timeline tests use in-memory identifiers and exact time
  values only.

## 12. Testing

`tests/project/timeline_model_test.cpp` covers:

- Clip type, source in/out, and timeline duration helpers.
- Video/audio track compatibility.
- Track content end and implicit gaps, including overlaps.
- Effective sequence duration with and without an explicit end.
- Sequence marker ownership and stable identity.
- Clip marker coordinates, insertion range, and removal.
- Valid linked audio/video clips.
- Incomplete, same-track, and out-of-sync link groups.
- Content beyond an explicit end.
- Timeline range overflow.
- Clip markers left outside a trimmed source range.
- Sequence removal when markers would otherwise be discarded silently.

The project model, media model, and validation tests remain deterministic and do
not use real media, a clock, a network, a GPU, or Qt.

## 13. Relationship to other documents

- [Project data model](PROJECT_DATA_MODEL.md) describes the surrounding project,
  media library, metadata, settings, and general validation model.
- [Media data model](MEDIA_DATA_MODEL.md) describes the referenced sources and
  technical metadata. Timeline clips reference project media by `MediaId`.
- [Core types](CORE_TYPES.md) describes `TimeValue`, `TimeRange`, and strong
  identifiers.
- [Timebase system](TIMEBASE_SYSTEM.md) describes exact timebase conversions and
  frame/sample alignment. Timeline placement itself stays in 240 kHz ticks.
