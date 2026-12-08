# Media data model

This document describes the Qt-independent media data model implemented in
`src/media/`. The model describes imported or otherwise represented media
sources, their streams, formats, and technical properties. It is authoritative
metadata, not media content: the model types themselves do not read files,
probe containers, decode frames or samples, generate thumbnails or waveforms,
create proxies, play media, or serialize themselves. Probing is a separate
service inside the media module and is described in
[Media probing](MEDIA_PROBING.md).

The project data model references media sources through
`keymist::core::types::MediaSourceId`. Technical media metadata lives in the
media module and is never copied into project objects. See
[Project data model](PROJECT_DATA_MODEL.md) for the project side of the
relationship.

## 1. Purpose and scope

The media model answers these questions without touching the filesystem:

- Which media sources does a project know about?
- What kind of source is each one, and where is it expected to be?
- Is the source known to be available, or is it missing, offline, unreadable, or
  unsupported?
- How complete is its technical metadata?
- Which elementary streams does it contain, and what are their types and
  properties?
- Which format, codecs, resolution, frame rate, sample rate, channel layout,
  color properties, and image animation properties have been established?

The model is deliberately descriptive and does not touch the filesystem. The
probing service described in [Media probing](MEDIA_PROBING.md) produces
`ProbedMedia` and `MediaSourceUpdate` values; the media model validates and
stores them. Importing remains a future layer.

## 2. Non-goals

The current implementation does not include:

- container probing inside the model types; the separate probing service
  performs it and is documented in [Media probing](MEDIA_PROBING.md);
- decoding, encoding, demuxing, muxing, or transcoding;
- playback, rendering, color management, or HDR processing;
- thumbnail, waveform, proxy, or cache generation;
- file existence checks, permission checks, hashing, or content fingerprints
  inside the model types;
- relinking UI, import UI, or automatic source replacement;
- serialization, project files, or schema migration;
- linking FFmpeg or depending on Qt, the GPU, the network, or platform APIs
  inside the model.

These are future layers. The model provides stable values and boundaries for
them to use.

## 3. Design principles

- **Identity is not a path.** `MediaSourceId` is a generated UUIDv7 value. Paths,
  filenames, stream indexes, and metadata never define identity.
- **Availability is separate from technical properties.** A missing source keeps
  all detected metadata.
- **Unknown is represented explicitly.** Missing optional values are
  `std::nullopt`; they are never replaced with zero, a default codec, or BT.709.
- **Metadata has a status.** Unknown, not analyzed, partial, detected, and failed
  are distinct states.
- **Streams are source-local.** A stream is identified by its index inside one
  source, not by a project-wide identifier.
- **Value semantics.** Types are copyable values with no dynamic polymorphism,
  no observers, and no hidden file access.
- **Pure validation.** Validation reports findings and never mutates or repairs
  data.
- **Derived data stays outside.** Thumbnails, waveforms, proxies, and decoded
  samples do not belong in this model.

## 4. Module boundaries and dependency direction

```text
keymist_core    <- keymist_media <- keymist_project
```

- `keymist_media` is a static library that depends only on `keymist_core`.
- `keymist_project` may depend on `keymist_media`; the reverse is forbidden.
- `keymist_media` includes no project, timeline, UI, Qt Widgets, playback,
  rendering, FFmpeg, decoding, or serialization header.
- Media tests link `keymist_media` and GoogleTest only. They do not link Qt or
  the project model.

The public headers are under `src/media/include/keymist/media/`. Private helpers
are under `src/media/src/`.

## 5. Terminology

| Term | Meaning |
| --- | --- |
| Media source | One represented input such as a file, image sequence, or generated source. |
| Stream | One elementary stream inside a source, such as a video, audio, subtitle, or data stream. |
| Format | Container or file format, such as MP4 or Matroska. Distinct from codec. |
| Codec | Elementary encoding identity, such as H.264 or AAC. |
| Availability | Whether the source is expected to be reachable and usable. |
| Metadata status | How much technical metadata has been established. |
| Location | Original and current path plus availability. |
| File identity | Optional caller-supplied hints such as size or modification time. |
| Catalog | A collection of media sources with unique identities. |

## 6. Identity model

`MediaSourceId` is a strongly typed identifier declared with the other core
identifiers in `src/core/include/keymist/core/types/Ids.h` and instantiated in
`src/core/src/types/Ids.cpp`.

- It is generated with `MediaSourceId::generate()` (UUIDv7) for new sources.
- It can be parsed from a UUID with `MediaSourceId::fromUuid()`.
- Nil is never a valid identity.
- Identity survives rename, move, missing files, relinking preparation, and
  metadata updates.
- Streams do not have project-wide identifiers. `MediaStream::index` is the
  source-local stream identity, and duplicate indexes within one source are
  rejected.

Project media assets keep their own `MediaId` and reference a source by
`MediaSourceId`. One source may be referenced by more than one asset.

## 7. Ownership and object graph

A `MediaCatalog` owns media sources. Each `MediaSource` owns its optional
`MediaFormat`, optional `ImageMetadata`, and `std::vector<MediaStream>`. Each
stream owns its optional `VideoStreamMetadata` or `AudioStreamMetadata`.

```mermaid
classDiagram
    class ProjectDocument
    class MediaLibrary
    class MediaAsset
    class MediaCatalog
    class MediaSource
    class MediaLocation
    class MediaFormat
    class MediaStream
    class VideoStreamMetadata
    class AudioStreamMetadata
    class ImageMetadata

    ProjectDocument *-- MediaLibrary
    ProjectDocument *-- MediaCatalog
    MediaLibrary *-- MediaAsset
    MediaAsset --> MediaSourceId : sourceId

    MediaCatalog *-- MediaSource
    MediaSource *-- MediaLocation
    MediaSource *-- MediaFormat : optional
    MediaSource *-- ImageMetadata : optional
    MediaSource *-- MediaStream
    MediaStream *-- VideoStreamMetadata : optional
    MediaStream *-- AudioStreamMetadata : optional

    MediaSource --> MediaSourceId
    MediaAsset --> MediaId
```

`MediaAsset` in the project layer is a logical reference: project display name,
bin membership, import time, and `mediaSourceId`. It does not duplicate paths,
duration, codecs, stream lists, resolution, or availability.

## 8. Media sources and locations

`MediaSource` is created from a `MediaSourceInfo`:

| Field | Purpose |
| --- | --- |
| `originalFileName` | Original display filename, bounded text. |
| `sourceType` | Local file, image sequence, generated, or unknown. |
| `category` | Video, audio, image, other, or unknown. |
| `location` | Original path, current path, availability. |
| `fileIdentity` | Optional size, modification time, canonical path, fingerprint. |
| `format` | Optional container/file format. |
| `duration` | Optional normalized duration in `core::types::TimeValue`. |
| `status` | Metadata status for the source. |
| `image` | Optional still/animated image metadata. |
| `streams` | Zero or more elementary streams. |

`MediaLocation` stores an original path and a current path. Relinking replaces
the current path, preserves the original path and source identity, and sets
availability to `Unverified`, because no file inspection occurred. Setting
availability is an explicit operation and never changes the path.

Paths are `std::filesystem::path` values. The model does not stat them, canonical-
ize them, or test whether they exist.

## 9. Availability model

`MediaAvailability` is intentionally richer than a boolean:

| Value | Meaning |
| --- | --- |
| `Unknown` | No availability information has been supplied. |
| `Unverified` | A path is known but has not been checked, including after relink. |
| `Available` | The source is known to be usable. |
| `Missing` | The source is known to be absent. |
| `Offline` | The source is on unavailable storage or a disconnected volume. |
| `Unreadable` | The source exists but cannot be read. |
| `Unsupported` | The source exists but its format is unsupported by the application. |

`isMediaUsable()` returns true only for `Available`. `requiresMediaAttention()`
returns true for `Missing`, `Offline`, `Unreadable`, and `Unsupported`. Unknown and
Unverified are normal pre-analysis states, not failures.

Availability never deletes or mutates technical metadata. A missing source keeps
its detected format, duration, streams, and image metadata.

## 10. Metadata status model

`MetadataStatus` describes the confidence and completeness of technical
metadata:

| Value | Meaning |
| --- | --- |
| `Unknown` | No status has been established. |
| `NotAnalyzed` | The source is known but has not been analyzed. |
| `Partial` | Some properties were established; others remain unknown. |
| `Detected` | Analysis completed and the model contains the detected values. |
| `Failed` | Analysis was attempted and failed; existing values are preserved. |
| `Unavailable` | The source cannot currently be analyzed because it is missing, offline, unreadable, or otherwise unavailable; existing values are preserved. |

The model deliberately keeps this separate from availability. "Not available" is
an availability state, not a metadata status, so a source can be missing while
its previously detected metadata remains `Detected` and intact.

```mermaid
stateDiagram-v2
    [*] --> Unknown
    Unknown --> NotAnalyzed : source registered
    NotAnalyzed --> Detected : analysis complete
    NotAnalyzed --> Partial : analysis incomplete
    NotAnalyzed --> Failed : analysis failed
    NotAnalyzed --> Unavailable : source unavailable
    Partial --> Detected : analysis completed later
    Partial --> Failed : later analysis failed
    Partial --> Unavailable : source became unavailable
    Failed --> Partial : retry produced values
    Failed --> Detected : retry complete
    Failed --> Unavailable : source unavailable
    Unavailable --> NotAnalyzed : source available again
    Detected --> Detected : source moved or relinked
```

Availability transitions are orthogonal:

```mermaid
stateDiagram-v2
    [*] --> Unknown
    Unknown --> Unverified : path supplied
    Unverified --> Available : inspected and usable
    Unverified --> Missing : not found
    Unverified --> Unreadable : read failed
    Unverified --> Unsupported : format unsupported
    Available --> Missing : file disappeared
    Missing --> Unverified : relinked
    Offline --> Unverified : storage remounted
    Unreadable --> Unverified : permissions changed
    Unsupported --> Unverified : support added or relinked
```

These diagrams describe intended state changes by future services; the model
itself only stores the current values.

## 11. Media classification

`MediaCategory` is the primary project-facing category: `Video`, `Audio`,
`Image`, `Other`, or `Unknown`. It is a classification hint, not proof that a
particular stream exists. A source can contain multiple stream types.

`MediaSourceType` distinguishes `LocalFile`, `ImageSequence`, `Generated`, and
`Unknown`. Only the metadata shape is implemented; no importer or generator
exists.

## 12. Formats and codecs

`MediaFormat` describes a container or file format:

- a stable identifier such as `mp4`;
- a display name such as `MPEG-4`;
- an optional MIME type;
- an optional file extension.

`CodecInfo` describes an elementary codec with an identifier and display name,
such as `h264` / `H.264 / AVC`. Formats and codecs are separate types so a
container is never conflated with its streams' codecs.

All metadata text is bounded and control-free (`isValidMetadataText()`). The
model does not maintain a central format registry and does not claim support for
any format. `ErrorCode::UnsupportedMediaFormat` is reserved for future analysis
services.

## 13. Streams

`MediaStream` represents one elementary stream:

| Field | Purpose |
| --- | --- |
| `index` | Source-local identity; unique within a source. |
| `type` | Video, audio, subtitle, data, or unknown. |
| `codec` | Optional codec identity. |
| `language` | Optional language tag or label. |
| `title` | Optional display title. |
| `duration` | Optional stream duration. |
| `bitrateBitsPerSecond` | Optional positive bitrate. |
| `status` | Metadata status for this stream. |
| `video` | Optional video metadata, only for video streams. |
| `audio` | Optional audio metadata, only for audio streams. |

A source may contain several streams of the same type, such as multiple audio
languages or multiple video angles. Stream identity is therefore not the stream
type. Duplicate `index` values within one source are rejected at construction.

Subtitle and data streams are represented generically. No subtitle parser or
data-stream processor exists.

## 14. Video metadata

`VideoStreamMetadata` stores optional technical properties:

- resolution (`core::video::VideoResolution`);
- nominal and average frame rate (`core::time::FrameRate`);
- frame-rate mode (`Constant`, `Variable`, `Unknown`);
- timebase (`core::time::Timebase`);
- scan (`core::video::VideoScan`);
- pixel aspect ratio (`core::video::PixelAspectRatio`);
- color metadata (`core::video::Colorimetry`, matrix, range);
- bit depth and pixel-format text;
- bitrate;
- duration and timestamp range using exact core time types.

For variable frame rate media, nominal and average rates are descriptive. Actual
per-frame timestamps are authoritative and belong to the future decoding layer,
not to this model. No frame count or per-frame table is stored here.

The model reuses existing core value types. It does not define a second
resolution, frame-rate, scan, aspect-ratio, timebase, or time-range type.

## 15. Audio metadata

`AudioStreamMetadata` stores optional technical properties:

- sample rate (`core::time::SampleRate`);
- channel count and `ChannelLayout`;
- bit depth and sample-format text;
- bitrate;
- duration and timebase;
- sample count.

Sample rate, channel count, layout, sample format, and duration are independent.
A missing value is never derived from another. Standard layouts (mono, stereo,
2.1, 5.1, 7.1) must agree with a supplied channel count; `Custom` and `Unknown`
accept any positive count.

No resampling, mixing, routing, waveform generation, or playback is implemented.

## 16. Image and animation metadata

`ImageMetadata` reuses `VideoResolution` as the positive pixel-dimension type.
It also stores optional pixel aspect ratio, bit depth, color metadata, alpha,
orientation, and `ImageAnimationMetadata`.

`ImageAnimationMetadata` records:

- `AnimationStatus`: unknown, static, or animated;
- optional frame count;
- optional duration;
- optional loop flag.

A static image and an animated image are distinguished explicitly. The model
does not guess from a file extension, decode frames, or apply orientation.

## 17. Color metadata

`ColorMetadata` keeps these properties separate:

- `core::video::Colorimetry` (reused from the core video format model);
- `MatrixCoefficients`;
- `ColorRange`.

Missing values mean "not known". The model must not assume BT.709, limited
range, sRGB, or any other default when a probe did not report it. HDR is
represented only by the colorimetry profile (BT.2100 PQ or HLG); static HDR
mastering metadata is deferred. No color management or tone mapping is
implemented.

## 18. Unknown metadata rules

- Optional scalar and value properties use `std::optional`.
- Optional text fields use `std::optional<std::string>`.
- Containers use empty vectors, never placeholder elements.
- Enums have an explicit `Unknown` value where appropriate.
- A missing value is never replaced by zero, an empty codec, a default frame
  rate, or a default channel layout.
- Validation reports unknown or incomplete metadata as a warning; it does not
  invent values.
- A partial update replaces only fields that are present in the update. It does
  not clear fields or turn detected values into unknown values.

## 19. Validation model

`MediaValidation.h` provides pure checks:

- `validateMediaSource(const MediaSource&)`;
- `validateMediaCatalog(const MediaCatalog&)`.

Findings have three severities:

| Severity | Meaning |
| --- | --- |
| `Fatal` | Structurally broken data, such as a nil identity or duplicate source identity. |
| `Error` | A value violates its own invariant, such as an invalid path or negative duration. |
| `Warning` | Recoverable information: missing media, unknown/partial metadata, failed detection, or an unknown stream type. |

Validation never edits, repairs, or normalizes a source or catalog. Construction
and update operations use `core::errors::Result` and `core::errors::Error` for
expected failures. Validation returns a report because findings are not a single
failure: several independent issues can coexist.

The project layer aggregates media findings through its own validation report
and additionally checks that every project media asset references a source that
exists in the project's catalog.

## 20. Project integration

`ProjectDocument` owns both a `MediaLibrary` and a `MediaCatalog`.

```text
ProjectDocument
  ├── MediaLibrary (bins and MediaAsset records)
  │     └── MediaAsset -> MediaSourceId
  └── MediaCatalog
        └── MediaSource (authoritative technical metadata)
```

- `MediaAsset` stores `MediaSourceId`, a project display name, a bin identity,
  and an import timestamp.
- Removing an asset removes only the project reference. It never deletes the
  source record or the source file.
- Relinking and availability changes are operations on the media catalog, not
  on the project asset.
- Project validation reports a fatal `UnknownMediaSourceReference` when an asset
  references a source that is absent from the project catalog.
- Project validation uses the source's known duration to check clip source
  ranges, and the source's availability/status for warnings.

This direction keeps one authoritative representation of technical metadata and
prevents the project model from growing a parallel media model.

## 21. Threading and ownership

- `MediaSource`, `MediaCatalog`, `MediaAsset`, and `ProjectDocument` are mutable
  values owned by one thread at a time.
- There is no internal locking, no global registry, and no observer mechanism.
- Concurrent reads are safe only while no thread mutates the object.
- Returning a `MediaSource` by value is the intended way to cross a thread
  boundary. A worker receives a copy, performs analysis, and returns either an
  updated `MediaSource` or a `MediaSourceUpdate`.
- Pointers returned by `findSource()`, `findStream()`, and `findAsset()` are
  owned by their container and are invalidated by mutation or container growth.
  Do not retain them across a mutation or thread handoff.

## 22. Background probing boundary

The media model is now populated by the probing service in
[Media probing](MEDIA_PROBING.md). That service follows this boundary:

1. The owning thread copies the source identity, current path, and any existing
   metadata needed for comparison.
2. A worker opens and probes the file without holding project or catalog
   pointers.
3. The worker produces a `MediaSourceUpdate` containing only properties it
   actually established.
4. The owning thread applies the update through
   `MediaCatalog::updateSource()` or `MediaSource::withUpdate()`.
5. Availability is updated separately, based on the probe result, through
   `MediaCatalog::setSourceAvailability()`.
6. Validation runs again on the owning thread.

This keeps file I/O, process execution, and platform code out of the model and
out of constructors. The implemented service probes without decoding, fills only
values it actually established, reports failures through `ProbeFailure`, and
documents cancellation, timeouts, and caching in
[Media probing](MEDIA_PROBING.md). It does not link FFmpeg: it runs an optional
external `ffprobe` executable behind a backend interface.

## 23. Testing and verification

The media tests live in `tests/media/` and are registered as
`keymist_media_tests`:

- `media_types_test.cpp` covers enum forms, predicates, metadata text, channel
  layouts, and `MediaSourceId` stability.
- `media_source_test.cpp` covers locations, relinking, formats, multiple streams,
  duplicate stream indexes, video/audio/image metadata, unknown values, partial
  updates, and identity preservation.
- `media_catalog_test.cpp` covers adding, finding, removing, relinking,
  availability changes, partial updates, duplicate rejection, and equality.
- `media_validation_test.cpp` covers clean sources, missing media, every
  incomplete metadata state, unknown categories, invalid sources, and catalog
  aggregation.

The tests are deterministic and require no real media file, filesystem
inspection, GPU, network, clock, decoding, playback, or serialization. Debug and
Release test runs are recorded in the task report; CI and non-Windows
verification depend on the available environment.
