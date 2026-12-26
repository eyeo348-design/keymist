# Media probing and metadata extraction

This document describes the media probing system implemented in
`src/media/probe/` (public headers in `src/media/include/keymist/media/probe/`).
Probing inspects a media file without decoding it and produces validated values
in the existing Keymist media model.

The system does not import media, create project assets, build a library view,
decode frames or samples, render, generate thumbnails or waveforms, create
proxies, transcode, play, or serialize anything. It reads container and stream
headers and returns metadata. See [Media data model](MEDIA_DATA_MODEL.md) for the
types it produces and [Project data model](PROJECT_DATA_MODEL.md) for the side
that consumes media identity.

**Verification status:** implemented and unit-tested on Windows/MSVC with a
deterministic fake backend and, with an opt-in native FFmpeg backend enabled,
against real synthetic media built with FFmpeg 9.1. FFmpeg-enabled builds are
covered by a dedicated CI job; external `ffprobe` default behavior remains the
default probe path.

## 1. Scope

In scope:

- inspect one file, a bounded batch, or a bounded asynchronous batch;
- extract container, video, audio, subtitle/data, image, and animated-image
  metadata into Keymist domain types;
- distinguish basic header probing from explicit extended container probing;
- report structured errors that integrate with `keymist_core` errors and logging;
- cache successful results cheaply and invalidate them when the file changes;
- apply results to a `MediaSource` without owning the project or catalog;
- survive missing tools, timeouts, crashes, malformed output, and cancellation.

Out of scope, deliberately:

- decoding or validating the bitstream beyond header parsing;
- keyframe indexes, thumbnails, waveforms, loudness, or frame inspection;
- network, URL, device, or stream probing;
- import/library/timeline UI and background job UI;
- automatic project asset creation, persistence, or relinking UI;
- recording or writing metadata back to files.

## 2. Placement and dependency direction

Probing lives in the existing `keymist_media` library. No new Keymist target was
introduced. The dependency direction is unchanged:

```text
app        -> ui, project, media, ...
project    -> media, core
media      -> core + C++ standard library + platform process/thread APIs
core       -> C++ standard library only
```

`keymist_media` remains Qt-free. It does not depend on Qt Widgets, the UI, the
project module, playback, decoder libraries, or serialization. It links
`Threads::Threads` for the worker pool; on Windows that imported target is
effectively empty, on POSIX it adds the thread flags. Process execution is
implemented directly against the platform API instead of `QProcess`, so no Qt
dependency is created.

Components:

| Component | Responsibility |
| --- | --- |
| `ProbeService` | Public entry point. Single/batch/async probing, bounded worker pool and queue, progress, cancellation, timeouts, cache integration, filesystem identity validation. |
| `ProbeBackend` | Abstract synchronous inspector. Owns no threads and no state beyond what its implementation documents. |
| `FfprobeBackend` | Backend that runs the external `ffprobe` executable and returns its JSON. |
| `detail::runProcess` | Internal process runner: argument vector execution, bounded output, timeout, cancellation, abnormal-termination detection. |
| `ProbeJson` | Strict, bounded UTF-8 JSON parser with lexical number preservation. |
| `ProbeNormalizer` | Maps the ffprobe JSON schema into `ProbedMedia` and reports warnings or structured failures. |
| `ProbeCache` | Bounded, thread-safe cache of successful normalized results. |
| `ProbedMedia` | Values-only result plus conversion to `MediaSourceUpdate`. |

Data flow:

```text
path + ProbeOptions
      |
      v
ProbeService -- filesystem check, identity, cache lookup
      |
      v
ProbeBackend (ffprobe executable or a test/custom backend)
      |  payload (JSON) or ProbeFailure
      v
ProbeNormalizer -- strict parse, exact conversion, warnings
      |
      v
ProbedMedia --(toMediaSourceUpdate)--> MediaSource::withUpdate()
      |
      v
ProbeResult / ProbeBatchResult / ProbeTask
```

The service never returns `MediaSource` objects directly. Callers apply the
update, which keeps ownership of `MediaCatalog` and `ProjectDocument` outside
the probe.

## 3. Backend decision

The backend boundary exists because the choice of inspection tool is a real
architectural and licensing decision, not a detail. Alternatives considered:

| Option | Advantages | Costs / risks | Decision |
| --- | --- | --- | --- |
| Link `libavformat`/`libavcodec` directly | In-process, lowest per-file latency, no tool discovery | Distributes FFmpeg code; LGPL obligations (shared libraries, replaceability, source offer); ABI and version coupling; build and CI complexity on every platform; larger binary | Opt-in native backend (`KEYMIST_ENABLE_FFMPEG=ON`); external `ffprobe` remains the default |
| Run external `ffprobe` | No FFmpeg code linked or bundled; tool can be replaced or upgraded independently; process isolation contains crashes; JSON is simple to validate; same tool users already have | Requires an external executable; process startup and IPC cost; schema differs between versions; output/timeouts must be hardened | **Chosen** |
| Platform APIs (Media Foundation, AVFoundation, GStreamer) | Native and no external tool on the target platform | Platform-specific code paths, uneven format coverage, licensing/dependency complexity, more code to maintain | Not chosen |
| Hand-written container parsers | No external dependency | Large, risky, incomplete, and constantly changing; duplicates an existing mature tool | Not chosen |
| MediaInfo/libmediainfo backend | Broad format coverage, structured output | Another external dependency with its own license and packaging story; less direct access to exact rational values | Deferred; fits behind the same interface |
| Fully in-process custom C API wrapper | Control over exact fields | Reintroduces the FFmpeg linking problem and a decoder dependency | Not chosen |

The interface is intentionally the abstraction that is justified: it isolates
the external tool, makes the service testable with a deterministic fake, and
leaves room for a different backend later. A deeper abstraction (per-format
prober plugins, a generic property graph, or a decoder abstraction) would be
premature and is not present.

### 3.1 Why an external executable

- **Licensing separation.** Keymist does not link, statically or dynamically, any
  FFmpeg library. The external `ffprobe` program is a separate work. This keeps
  the Keymist binary free of FFmpeg code and removes the LGPL relocation and
  source-offer obligations that linking would trigger.
- **Failure containment.** A malformed file or a backend bug can crash the
  child process without taking down the application.
- **Independent updates.** A packaged or user-provided tool can be updated
  without rebuilding Keymist, and a different inspection tool can be added
  behind the backend interface.
- **Honest scope.** Keymist does not need frame decoding for metadata extraction,
  so it does not pay for a decoder stack.

Costs accepted: the tool must be present, process startup is slower than an
in-process call, output must be bounded, and the ffprobe JSON schema must be
treated as external input.

### 3.2 How the executable is invoked

`FfprobeBackend` builds a `std::vector<std::string>` of arguments and passes them
directly to the platform process API. It never builds a shell command line and
never invokes a shell. The probe path is one argument, so spaces, quotes,
Unicode, and metacharacters are not reinterpreted.

Basic arguments:

```text
-hide_banner -v error -print_format json -show_format -show_streams -show_error -i <path>
```

Extended adds:

```text
-show_chapters -show_programs
```

There is no decode flag, no `-read_intervals` full-file scan, and no network
input. `ffprobe` reads headers and container indexes as needed by its own
implementation; Keymist itself never decodes frames or samples.

Version discovery runs `-version` lazily on first use, is cached, and is bounded
by its own timeout and output limit. A configured `versionOverride` skips the
query, which is useful for packaged builds where the tool version is known. If
version discovery fails, the backend reports `"unknown"` and continues; version
is used for cache identity and provenance, not for correctness.

### 3.3 Licensing and dependency review

- The repository does not vendor, download, or redistribute FFmpeg. FFmpeg is
  linked only when the application is configured with `KEYMIST_ENABLE_FFMPEG=ON`,
  which is off by default; `cmake/FindFFmpeg.cmake` then validates headers,
  libraries, and ABI versions for `libavformat`, `libavcodec`, and `libavutil`.
- `ffprobe` remains the default **external, optional run-time tool**. If it is
  not installed, probing fails with a structured backend-unavailable error; the
  rest of the application is unaffected. The native backend is not silently
  selected.
- FFmpeg and ffprobe licensing depends on the exact binary: LGPL v2.1+ for a
  default build, GPL v2+ if built with `--enable-gpl`, and unredistributable if
  built with `--enable-nonfree`. Re-distributing a tool binary would require its
  own license review and compliance, which is documented in
  [`docs/development/LICENSE_AUDIT.md`](../development/LICENSE_AUDIT.md) and
  [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md).
- The probe code does not copy FFmpeg source, headers, or license text into
  Keymist. It parses JSON text described by ffprobe's documented output format.
- Codec patent questions are independent of copyright licensing and remain a
  separate future review.
- No network access, telemetry, or remote metadata lookup occurs.

## 4. What is extracted

All fields are optional. A value that the backend does not provide, or that
fails validation, remains absent; it is never fabricated.

### 4.1 Container

- format identifier (`format_name`, e.g. `mov,mp4,m4a,3gp,3g2,mj2`);
- long display name (`format_long_name`) when present;
- file extension, derived from the requested path, not from backend text;
- container duration when present;
- file size from the filesystem identity, not from the backend's `size` field;
- chapters and programs are ignored by the current normalizer even in Extended
  mode; they are requested so a future normalizer can use them without changing
  the backend contract. This is a documented limitation, not extracted metadata.

### 4.2 Video streams

- codec identifier and long name when present;
- width, height, and pixel aspect ratio;
- nominal frame rate (`r_frame_rate`) and average frame rate
  (`avg_frame_rate`) as exact rationals;
- frame-rate mode: `Constant` when both rates are present and equal, `Variable`
  when both are present and differ, `Unknown` when either is missing;
- timebase (`time_base`) as seconds per tick;
- stream duration from `duration` or `duration_ts` + timebase;
- bit rate;
- pixel format, bit depth, and color range/matrix/colorimetry when present;
- field order and scan mode (progressive, interlaced top/bottom field first)
  when the values are consistent;
- rotation from the legacy `rotate` tag or a display-matrix side-data entry,
  converted to `ImageOrientation`;
- language and title tags;
- attached-picture disposition, used only to classify cover art.

### 4.3 Audio streams

- codec identifier and long name when present;
- sample rate as an exact `SampleRate`;
- channel count and channel layout, validated against each other;
- sample format and bit depth when present;
- bit rate and stream duration;
- language and title tags.

A layout that contradicts the channel count (for example `stereo` with six
channels) becomes `ChannelLayout::Custom` with an `UnsupportedValue` warning
rather than being silently truncated.

### 4.4 Subtitles, data, and unknown streams

- Each stream is retained with its index, type, codec, language, and title when
  available.
- Text subtitles are represented as subtitle streams. Nothing is rendered,
  extracted, or converted.
- Data and attachment-like streams are represented as data streams.
- A stream whose type is not recognized is retained as `StreamType::Unknown` and
  produces an `UnknownStreamType` warning. It is not dropped.

### 4.5 Images and animated images

An image is recognized by container format or extension, by a single-frame video
stream with no duration, or by an attached picture with no audio. Image metadata
includes resolution, pixel aspect ratio, bit depth, color metadata, alpha
(presence inferred from the pixel format), orientation, and animation state.

Animation state is `Static` for one frame, `Animated` for more than one frame,
and `Unknown` when the frame count is not available. Animation duration is the
stream/container duration when known. A still image and an animated image use
the same `ImageMetadata` type.

### 4.6 Basic versus extended probing

| Mode | Requests | Intended use |
| --- | --- | --- |
| `ProbeDepth::Basic` | format, streams, error | Default. Sufficient for import, display, and validation. |
| `ProbeDepth::Extended` | basic + chapters, programs | Explicit request for extra container structure. |

Extended probing is opt-in per request. It reads additional container header
information; it still does not decode frames or samples, scan the full payload,
or generate previews. Cache identity includes depth, so a basic result never
satisfies an extended request.

## 5. Normalization rules

The normalizer (`normalizeFfprobeJson`) is the only place where backend text is
turned into Keymist types. It validates strictly and reports why a value was
ignored.

- **No invention.** Missing keys stay absent. Invalid numeric values, negative
  dimensions, zero rates, out-of-range channel counts, and inconsistent scan
  combinations are ignored with a warning.
- **Exact rationals.** Frame rates are parsed as `numerator/denominator` with
  signed 32-bit normalization, not as floating-point values. `30000/1001` stays
  `30000/1001`. A zero or malformed rate is absent.
- **Exact time where possible.** Decimal seconds are converted to 240 kHz
  `TimeValue` ticks exactly when the decimal is exactly representable; otherwise
  the nearest tick is used and an `InexactTime` warning is emitted. Exponent
  notation falls back to a bounded double conversion and is always marked
  inexact. `duration_ts` is converted through the stream timebase with exact
  rational arithmetic when possible.
- **Duration fallback.** If the container has no duration, the longest stream
  duration is used and a `DurationFromStream` warning is recorded.
- **CFR/VFR is a comparison, not a measurement.** Equality of `r_frame_rate` and
  `avg_frame_rate` is the only evidence available without decoding. A file with
  irregular timestamps can therefore still be labelled Constant if the two
  reported rates match; the limitation is documented rather than hidden.
- **Conflicts are preserved.** A duplicate stream index keeps the first stream
  and warns. A layout/channel contradiction becomes `Custom`. Conflicting or
  unsupported values do not overwrite known-good values.
- **Unknown stream types are preserved.** They are not silently dropped; the
  overall status becomes `Partial`.
- **Status.** `Detected` means video/audio/image metadata was established with no
  warnings that indicate missing required data. `Partial` means something was
  missing, ignored, or contradictory. `Unavailable` and `Failed` are used when
  the probe could not produce usable metadata.
- **Provenance.** Each result records backend identifier, backend version, probe
  depth, probe time, and the file identity used at probe time. This is stored in
  `ProbedMedia`, not inside `MediaSource`, because the media model describes
  technical facts, not the observing tool.

Warnings are non-fatal observations (`MissingField`, `InvalidField`,
`UnsupportedValue`, `UnknownStreamType`, `InexactTime`, `DurationFromStream`,
`MissingStreamIndex`, `DuplicateStreamIndex`, `MetadataIncomplete`). A warning
never replaces a value with a guess.

### 5.1 Untrusted input

- The probe path is treated as untrusted but is passed only as a process
  argument, never through a shell.
- Backend JSON is limited by byte size, nesting depth, element count, and stream
  count before it is normalized.
- Backend text is diagnostic only. It is never executed, evaluated, used as a
  path, or treated as instructions.
- Invalid UTF-8 is rejected by the JSON parser.
- Standard error is bounded and used only to classify a failure.
- Output text in errors is bounded by the process runner and the JSON limits.
- No network probing and no URL input are supported.

## 6. Service, threading, and cancellation

### 6.1 API

- `probeOne(path, options)` — synchronous on the calling thread.
- `probeBatch(paths, options, progress)` — synchronous bounded batch on the
  calling thread; progress runs after each file.
- `probeAsync(paths, options, completion, progress)` — queues a task and returns
  `Result<std::shared_ptr<ProbeTask>, ProbeFailure>`. `ProbeTask::wait()` blocks
  until the batch finishes and may be called repeatedly.
- `clearCache()` and `cacheSize()` for explicit cache control.

Defaults: 2 workers, 32 queued tasks, 256 files per batch, cache enabled with
128 entries, 5 s per-file timeout, 8 MiB output cap, 256 streams, JSON depth 32.
Values are validated before use; worker count is clamped to 1–32 and queue depth
to 1–4096. Invalid options produce `InvalidRequest`.

### 6.2 Concurrency model

- A batch is one job. Each job is processed sequentially file by file inside one
  worker, so a single large batch cannot occupy every worker.
- Concurrency across jobs is bounded by the number of workers. The queue is
  bounded; when it is full, `probeAsync` returns `ResourceExhausted` instead of
  blocking or growing without limit.
- The GUI thread is never used for probing unless the caller explicitly calls the
  synchronous API there. The asynchronous API is the non-blocking path.
- Each file has its own timeout. The external backend terminates and reaps the
  child process on timeout, cancellation, or bounded-output overflow. A custom
  in-process backend must honor the timeout itself; the service cannot forcibly
  stop arbitrary C++ code.
- Progress and completion callbacks run on service worker threads. They must not
  block indefinitely and must not call back into a destroyed service.
- Destroying the service stops accepting work, cancels queued tasks, requests
  cancellation for running work, joins the workers, and publishes a terminated
  result for outstanding tasks. A `ProbeTask` handle may outlive the service;
  `wait()` then returns a cancelled batch rather than blocking forever.
- A completion callback that has not started when shutdown begins is
  suppressed. A progress callback already running as part of a batch finishes
  before the destructor returns, because the destructor joins every worker.
  Neither callback can run after destruction has returned.

### 6.3 File checks before probing

The service verifies, in order: path status, existence, regular-file type, size,
last-write time, canonical path, and a cheap readability open. Missing files,
directories, special files, and unreadable files fail with a structured
`FileNotFound`, `InvalidRequest`, or `AccessDenied` before any backend runs. No
media payload is read for these checks beyond what the operating system needs to
open the file.

## 7. Errors

Every failure carries a `ProbeFailureKind`, an optional `core::errors::Error`
with module `"media"`, the requested path, and optionally a stream index. The
kind is the precise cause; the shared error code integrates with the application
error system.

| `ProbeFailureKind` | Shared `ErrorCode` | Suggested availability |
| --- | --- | --- |
| `InvalidRequest` | `InvalidArgument` | — |
| `FileNotFound` | `FileNotFound` | `Missing` |
| `AccessDenied` | `FileAccessDenied` | `Unreadable` |
| `FileReadFailed` | `FileReadFailed` | `Unreadable` |
| `UnsupportedFormat` | `UnsupportedMediaFormat` | `Unsupported` |
| `CorruptMedia` | `MediaProbeCorruptMedia` | `Unreadable` |
| `TruncatedMedia` | `MediaProbeCorruptMedia` | `Unreadable` |
| `NoStreams` | `MediaProbeNoStreams` | — |
| `BackendUnavailable` | `MediaProbeBackendUnavailable` | — |
| `BackendInitializationFailed` | `MediaProbeBackendFailure` | — |
| `BackendFailure` | `MediaProbeBackendFailure` | — |
| `BackendCrashed` | `MediaProbeBackendFailure` | — |
| `BackendTimeout` | `MediaProbeTimeout` | — |
| `Cancelled` | `OperationCancelled` | — |
| `InvalidOutput` / `MalformedJson` | `MediaProbeInvalidOutput` | — |
| `MissingMetadata` | `MediaProbeMissingMetadata` | — |
| `ResourceExhausted` | `MediaProbeResourceExhausted` | — |
| `InternalFailure` | `InternalFailure` | — |

`mediaAvailabilityFor()` returns the availability a caller *may* apply. A probe
never changes availability itself; the caller decides through
`MediaCatalog::setSourceAvailability()`. Failures that do not establish anything
about the file (timeout, cancellation, backend missing, invalid output) return
no availability suggestion.

Logging uses `KEYMIST_LOG_DEBUG` for cache hits and probe starts and
`KEYMIST_LOG_WARN` for failures and normalization failures. Backend output is
never logged unbounded.

## 8. Cache

`ProbeCache` stores successful normalized results in memory. It is owned by the
service and is not global.

- **Identity:** absolute canonical path + backend identifier + backend version +
  probe depth.
- **Freshness:** caller-supplied file size and last-write time must match. The
  canonical path participates in the key. The cache never reads, hashes, or
  fingerprints the file, so it costs no extra I/O beyond the filesystem
  observations the service already performs.
- **Bounded:** least-recently-used eviction; default 128 entries.
- **Thread-safe:** a mutex protects entries, index, and statistics.
- **Failures are not cached.** Only successful `ProbedMedia` values are stored.
- **Invalidation:** a size or mtime change invalidates and removes the entry.
  Replacing a file with different content but the same size and mtime is a
  documented limitation; only a caller-provided fingerprint could detect it, and
  computing one is deliberately avoided.
- **Statistics:** entries, hits, misses, evictions, invalidations.
- **Backend version** participates in the key, so updating the tool does not
  serve results produced by the old one.

The cache is a performance aid, not a source of truth. Callers can bypass it per
request with `ProbeOptions::useCache = false`, and the service can disable it
entirely through `ProbeService::Config::cacheEnabled`.

## 9. Integration with the media model

`ProbedMedia` is values-only:

- `toMediaSourceUpdate()` creates a `MediaSourceUpdate` containing only fields
  the probe established.
- `applyToMediaSource(source, media)` validates the updated source and returns
  it by value. It does not mutate the input, change identity, change the original
  file name, change the source type, change paths, or create project assets.
- `MediaSource::withUpdate()` and `MediaCatalog::updateSource()` remain the only
  ways to apply updates. The probe does not own `MediaCatalog` or
  `ProjectDocument`.
- Re-probing after a relink or replacement is just another probe with the new
  path and current file identity. The catalog's relink operation updates the
  location; the next probe refreshes metadata and the cache key follows the new
  path.
- A caller that wants to mark availability applies
  `mediaAvailabilityFor(failure.kind)` through
  `MediaCatalog::setSourceAvailability()`. The probe never does this implicitly.

Future import wiring — not implemented here — would call the asynchronous API,
apply updated sources on the owning thread, and insert the result into a
catalog. Import UI, library browsing, and project asset creation are explicitly
out of scope for this task.

## 10. Testing

Probe tests are part of `tests/media/` and run in `keymist_media_tests`. They are
deterministic and require no real media file, clock, network, GPU, or installed
ffprobe for the model-level tests.

- `probe_json_test.cpp` — objects, arrays, scalars, lexical number
  preservation, escapes, surrogate pairs, duplicate keys, trailing data,
  malformed input, invalid UTF-8, depth, element, and size limits.
- `probe_normalizer_test.cpp` — video/audio/image mapping, multiple audio
  streams and layouts, mixed and unknown stream types, missing fields, duplicate
  indexes, conflicting metadata, CFR/VFR, exact rational frame rates, timebase
  and `duration_ts` conversion, duration fallback, stream limits, provenance,
  backend error objects, malformed/missing/empty output.
- `probe_cache_test.cpp` — hits, key separation by path/version/depth,
  size/mtime invalidation, incomplete identity, LRU eviction, clear/statistics.
- `probe_service_test.cpp` — single and batch probing, missing files and
  directories, invalid options, missing backend, backend failure propagation,
  cache reuse and bypass, replacement invalidation, progress, batch limits,
  bounded queue rejection, cancellation, completion callbacks, shutdown, and
  Unicode paths.
- `probe_error_test.cpp` — every kind maps to a known error code, distinction of
  backend failures, structured error fields, cancellation classification, and
  availability mapping.
- `probe_media_integration_test.cpp` — applying results to a `MediaSource`
  without changing identity, image metadata, non-clearing updates, invalid
  sources, and stream counting.
- `probe_process_test.cpp` — version query, valid probing, path passed as one
  argument, Unicode path round-trip, missing executable, timeout termination,
  corrupt, permission-denied, truncated, unsupported, and generic exit codes,
  crash detection, empty/malformed/streamless output, and cancellation.

Process-level tests build `keymist_fake_ffprobe`, a small deterministic program
that selects behaviour from the first line of the file named by `-i`
(`FAKE:valid`, `FAKE:multiaudio`, `FAKE:image`, `FAKE:timeout`, `FAKE:crash`,
`FAKE:corrupt`, `FAKE:permission`, `FAKE:truncated`, `FAKE:unsupported`,
`FAKE:generic`, `FAKE:malformed`, `FAKE:nostreams`, `FAKE:empty`). It uses
`wmain` on Windows so UTF-8 paths
round-trip, and it embeds the received path in its JSON so tests can verify that
the argument boundary preserved Unicode and escaping. Tests skip with an
explicit message if the fixture executable is unavailable; the rest of the suite
still runs.

The fake is a test fixture, not a media tool. It never reads media payloads and
does not demonstrate real container support.

## 11. Limitations and not implemented

- Real `ffprobe` integration is unverified locally because no executable is
  installed. The adapter compiles and is exercised through the fake process.
- The normalizer targets the ffprobe JSON schema. Other backends would need a
  normalizer or a common intermediate representation; none is implemented.
- Chapters and programs are requested in Extended mode but not yet mapped into
  Keymist types because the media model has no chapter/program types.
- CFR/VFR classification relies on reported rates and cannot be confirmed
  without decoding or timestamp analysis.
- Rotation handling depends on ffprobe exposing the tag or display matrix; not
  every container version does.
- Alpha is inferred from the pixel format, not from decoded pixels.
- The cache cannot detect same-size, same-mtime replacement. Full-file hashing
  is deliberately not performed.
- There is no persistent cache, no background job queue beyond the in-memory
  service, no retry policy, and no backoff.
- There is no import pipeline, library UI, relinking UI, thumbnail, waveform,
  proxy, transcode, playback, render, or serialization integration.
- Linux process execution is implemented with `fork`/`execv`/`poll`, but only
  Windows was built and tested locally. No Linux verification is claimed.
- CI runs FFmpeg-enabled coverage through a dedicated Linux job; Debug and
  Release results for the FFmpeg-disabled matrix remain local-only verification.

## 12. Related documents

- [Media data model](MEDIA_DATA_MODEL.md) — types, validation, availability, and
  metadata status produced by the normalizer.
- [Project data model](PROJECT_DATA_MODEL.md) — how project assets reference
  media sources.
- [Error handling](ERROR_HANDLING.md) — shared error system used by probe
  failures.
- [Third-party license audit](../development/LICENSE_AUDIT.md) and
  [licensing policy](../development/LICENSING_POLICY.md) — FFmpeg/ffprobe
  licensing conditions.
