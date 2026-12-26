# Media backend interface architecture

This document describes the media backend interface architecture introduced to
separate Keymist's media-processing systems from specific multimedia libraries
and backend implementations.

It establishes a stable foundation that supports the existing native FFmpeg
integration and the existing external `ffprobe` integration, and allows future
backends (decoding, preview, playback, audio, rendering) to be introduced
without changing Keymist's higher-level media workflows.

## 1. Architectural goals

- A stable, backend-independent media abstraction.
- Backend-independent media operations.
- Clear separation between media domain types and backend implementation
  details.
- Integration with the existing FFmpeg (`FfmpegBackend`) and `ffprobe`
  (`FfprobeBackend`) implementations.
- Explicit backend capabilities that reflect only actually implemented
  functionality.
- Predictable backend selection and lifecycle management.
- Consistent resource ownership, error handling, threading, and cancellation
  contracts.
- Extension points for future decoding, preview, playback, audio, and rendering
  systems.
- Compatibility with Windows and Linux.
- No mandatory FFmpeg dependency for the backend-independent interface.
- No Qt dependency in the backend-independent contracts.

This is an architectural foundation, not a complete media engine. Decoding,
preview, playback, audio output, rendering, and encoding are future work and
are represented only as capability bits and documented extension points.

## 2. Conceptual structure

```text
Keymist Application
        |
        v
Keymist Media Services   (ProbeService, future import/analysis services)
        |
        v
Media Backend Abstraction   (MediaBackend, MediaBackendCapabilities,
                             MediaBackendRegistry)
        |
        +-----------------------+
        |                       |
        v                       v
   FFmpeg backend         Future backend
   (FfmpegMediaBackend    (TBD)
    wrapping FfmpegBackend)
        |
        v
 FFmpeg libraries (optional, KEYMIST_ENABLE_FFMPEG=ON)
```

And in parallel, the existing external path:

```text
Keymist Application
        |
        v
Keymist Media Services   (ProbeService)
        |
        v
Media Backend Abstraction   (MediaBackend, MediaBackendRegistry)
        |
        v
   ffprobe backend
   (FfprobeMediaBackend    wrapping FfprobeBackend)
        |
        v
   ffprobe executable (external, resolved through PATH)
```

## 3. Layering

| Layer | Responsibility | Depends on |
|-------|----------------|------------|
| A. Media domain | Keymist-owned media concepts and value types (source, stream, format, timebase, rational frame rate, duration) | `keymist_core` only; no FFmpeg, no Qt |
| B. Backend contracts | `MediaBackend`, `MediaBackendCapabilities`, `MediaBackendRegistry` | `keymist_core`, `keymist_media` probe types; no FFmpeg, no Qt |
| C. Backend implementations | Concrete backends (`FfprobeMediaBackend`, `FfmpegMediaBackend`, future backends) | Backend-specific libraries as appropriate |
| D. Media services | `ProbeService` coordinates probing using backend contracts | `keymist_media` |

- Layer A and B contain no FFmpeg types and no Qt types.
- Layer C isolates backend-specific headers, objects, and resource management.
- `keymist_core` and `keymist_media` remain Qt-independent.

## 4. Media domain

The media domain lives in `keymist_media` (`src/media/`) and is unchanged by
this architecture. Relevant types:

- `MediaSource` / `MediaSourceInfo` — imported source identity and metadata.
- `MediaStream` — one elementary stream inside a source.
- `MediaFormat` — container format information.
- `ProbedMedia` — normalized probe result.
- `MediaCategory`, `StreamType`, `ChannelLayout`, `ColorRange`,
  `MatrixCoefficients`, `ImageOrientation`, etc.
- `core::types::Rational`, `core::types::Timebase`, `core::types::TimeValue`,
  `core::time::FrameRate`, `core::time::SampleRate` — exact rational time.

A file/URI identifying a source, an opened backend resource, a project media
asset, and a timeline clip are distinct concepts and are not collapsed into one
object.

## 5. Backend contracts

### 5.1 `MediaBackend` (`keymist/media/backend/MediaBackend.h`)

The stable contract between media services and a concrete backend:

- `identifier()` — stable identifier (`"ffprobe"`, `"ffmpeg"`) for diagnostics,
  cache identity, provenance, and registry selection.
- `displayName()` — human-readable name for UI and diagnostics.
- `version()` — backend version; `"unknown"` when unavailable.
- `availability()` — `BackendAvailability::Available`/`Unavailable`/`Unknown`.
- `capabilities()` — `MediaBackendCapabilities` bitmask of actually
  implemented operations.
- `probe(request, cancellation)` — container/stream metadata probing, delegated
  to the wrapped `ProbeBackend`; does not decode frames or samples.
- `probeBackend()` — access to the underlying `ProbeBackend` for use with
  `ProbeService`.

`MediaBackend` is intentionally small. It is not a giant collection of
unrelated methods. Decoding, preview, playback, audio, and rendering are
future extension points represented only by capability bits; no operation
contracts for them exist yet.

No FFmpeg type and no Qt type appears in this header.

### 5.2 `MediaBackendCapabilities` (`keymist/media/backend/MediaBackendCapability.h`)

A bitmask of capabilities with a `has()` tester. Capabilities reflect actual
implemented functionality:

| Capability | Meaning | Set by current backends |
|------------|---------|-------------------------|
| `Probing` | Container and stream metadata probing | Yes |
| `ContainerInspection` | Container format detection | Yes |
| `VideoStreamInspection` | Video stream metadata | Yes |
| `AudioStreamInspection` | Audio stream metadata | Yes |
| `SubtitleInspection` | Subtitle stream metadata | Yes |
| `ImageInspection` | Still-image inspection | Yes |
| `VideoDecoding` | Video decoding | No (future) |
| `AudioDecoding` | Audio decoding | No (future) |
| `ThumbnailExtraction` | Thumbnail extraction | No (future) |
| `WaveformAnalysis` | Waveform analysis | No (future) |
| `Filtering` | Filtering | No (future) |
| `Encoding` | Encoding | No (future) |
| `HardwareDecoding` | Hardware-accelerated decoding | No (future) |

Future capabilities are deliberately unset so capability checks remain honest.
A backend must not claim to support operations it cannot perform.

### 5.3 `BackendAvailability`

`Unknown`, `Available`, `Unavailable`. Reports whether the backend as a whole
can be used. Per-file probe failures are reported through `probe()` results,
not here.

## 6. Backend registry and selection

### 6.1 `MediaBackendRegistry` (`keymist/media/backend/MediaBackendRegistry.h`)

A lightweight, service-owned backend registry:

- `registerBackend(unique_ptr<MediaBackend>)` — takes ownership, returns the
  identifier; rejects duplicates.
- `backendIdentifiers()` — identifiers in registration order.
- `hasBackend(identifier)` — membership test.
- `findBackend(identifier)` — non-owning pointer or `nullptr`.
- `defaultBackend()` — currently selected default or `nullptr`.
- `setDefaultBackend(identifier)` — explicit selection; returns `false` for
  unknown identifiers.
- `clearDefaultBackend()` — clears the default.

Design rules:

- **Not a global, not a singleton.** An application or service creates one
  instance and owns it.
- **Thread-safe registration and lookup.** Callers must not mutate a registered
  backend concurrently with use.
- **Explicit, deterministic selection.** An identifier must be registered
  before it can be selected; the default never changes on its own; an
  explicitly selected backend is never silently replaced.
- The first registered backend becomes the default when none is selected.

## 7. Backend lifecycle

- Backend instances are owned by the registry or by the caller that creates
  them; `std::unique_ptr` expresses exclusive ownership.
- `ProbeService` takes ownership of a `ProbeBackend` (`std::unique_ptr`) and
  owns worker threads, bounded concurrency, batching, progress, caching, and
  task lifetime.
- A `MediaBackend` retains ownership of the wrapped `ProbeBackend`; the
  `probeBackend()` reference is valid for the lifetime of the `MediaBackend`.
- Backends are synchronous per call; asynchrony is provided by `ProbeService`.
- No hidden internal thread creation and no detached threads.

## 8. FFmpeg integration

The existing native FFmpeg implementation is reused unchanged:

- `FfmpegBackend` (`src/media/src/probe/FfmpegBackend.cpp`) performs probing
  through `avformat_open_input` / `avformat_find_stream_info` only, with an
  interrupt callback for cancellation and timeout, bounded `probesize`/
  `analyzeduration`, and RAII wrappers (`FfmpegRaii`) for FFmpeg resources.
- `FfmpegMediaBackend` (`src/media/src/backend/FfmpegMediaBackend.cpp`) adapts
  `FfmpegBackend` to the `MediaBackend` contract. `probe()` delegates to
  `FfmpegBackend::probe()`; no new probing logic is added.
- `FfmpegRuntime` reports Keymist-owned runtime/version/library information
  without leaking FFmpeg types.
- FFmpeg remains opt-in (`KEYMIST_ENABLE_FFMPEG=OFF` default); the
  FFmpeg-disabled build is fully functional and `FfmpegBackend::probe()`
  returns `BackendUnavailable`.

No FFmpeg type crosses the `MediaBackend` public header.

## 9. ffprobe integration

The existing external `ffprobe` implementation is reused unchanged:

- `FfprobeBackend` (`src/media/src/probe/FfprobeBackend.cpp`) runs ffprobe as
  an external child process, parses its JSON, and reports a structured
  `BackendUnavailable` failure when the executable is absent.
- `FfprobeMediaBackend` (`src/media/src/backend/FfprobeMediaBackend.cpp`)
  adapts `FfprobeBackend` to the `MediaBackend` contract. `probe()` delegates
  to `FfprobeBackend::probe()`; no new probing logic is added.
- `FfprobeBackend` remains the default backend selected by `Application.cpp`.
  The default is not silently changed.

No FFmpeg library is linked by the ffprobe path.

## 10. Operation interfaces

### 10.1 Media probing

Implemented through `ProbeBackend` / `ProbeService` / `MediaBackend::probe()`.
Preserved unchanged: existing `FfprobeBackend`, `FfmpegBackend`, metadata
normalization, error handling, cancellation behavior, and default backend
selection. No competing probing API is introduced.

### 10.2 Media source

`MediaSource` / `MediaSourceInfo` represent an imported source. Distinct from
a file/URI, an opened backend resource, a project media asset, and a timeline
clip. No new source-handle abstraction is introduced in this release.

### 10.3–10.6 Future operations (documented only)

Video decoding, audio decoding, preview/playback, and rendering/encoding are
extension points only:

| Area | Status | Contract |
|------|--------|----------|
| Video decoding | Future | Capability bit `VideoDecoding`; no operation contract yet |
| Audio decoding | Future | Capability bit `AudioDecoding`; no operation contract yet |
| Preview / playback | Future | Capability bits reserved; no contract yet |
| Rendering / encoding | Future | Capability bits `Encoding`/`Filtering`; no contract yet |

No decoder, playback, audio-output, or rendering pipeline is implemented.
Existing decoding/preview/rendering code, if any, is preserved and its
integration status documented, but no new speculative framework is created.

## 11. Ownership, lifetime, and resource management

- C++20 RAII; `std::unique_ptr` for exclusive ownership.
- `std::shared_ptr` only when shared lifetime is justified
  (`ProbeTask` uses `std::shared_ptr<ProbeTaskState}`).
- Backend instances: owned by the registry or caller; explicit cleanup.
- `ProbeService` owns its `ProbeBackend` and worker pool; destructor cancels
  work and joins workers.
- FFmpeg resources use the existing `FfmpegRaii` wrappers (`FormatContext`,
  `CodecContext`, `Dictionary`, `Packet`, `Frame`, `BufferRef`) with correct
  cleanup functions; move-only ownership; no leaks, double-free, or
  use-after-free.
- No backend-owned memory is exposed with undocumented lifetimes.
- No unnecessary copying of large media buffers.

## 12. Threading and cancellation

- `MediaBackend::probe()` is synchronous; `ProbeService` owns workers and
  async batches.
- Backends are not assumed thread-safe; concurrent use of one backend instance
  across threads is the caller's responsibility.
- No hidden internal thread creation and no detached threads.
- Cancellation uses the existing `ProbeCancellationToken` / steady-clock
  deadline, wired into FFmpeg's interrupt callback in `FfmpegBackend`.
- `ProbeService` destructor cancels work and joins all workers; no
  use-after-free on shutdown.
- No Qt threading types in backend-independent public contracts.

## 13. Error handling

- Backend-specific errors are translated into Keymist-owned types:
  `ProbeFailure` (`ProbeFailureKind`) maps to `core::errors::ErrorCode`.
- Categories include invalid media, unsupported format/codec, missing FFmpeg,
  file access, corrupt media, resource exhaustion, cancellation, timeout, and
  internal backend failure.
- FFmpeg errors are translated via `av_strerror` in `FfmpegRuntime`.
- Unsupported operations fail explicitly; cancellation is not confused with
  internal failure.
- No exceptions as normal control flow; result-based error handling.

## 14. CMake dependency structure

```
keymist_media
  +-- keymist_core
  +-- keymist_compile_options
  +-- Threads::Threads
  +-- (optional) FFmpeg::avformat/avcodec/avutil when KEYMIST_ENABLE_FFMPEG=ON
```

- `keymist_media` is Qt-independent and buildable with `KEYMIST_BUILD_APP=OFF`.
- The backend-independent interface (`MediaBackend`, `MediaBackendCapabilities`,
  `MediaBackendRegistry`) requires no FFmpeg and no Qt headers.
- FFmpeg linking is private to `keymist_media` via imported targets.
- `tests/media` links `keymist_media` and conditionally links FFmpeg targets
  when `KEYMIST_HAS_FFMPEG`.
- No new mandatory dependencies; no new mandatory CMake targets.
- The dependency graph has no circular dependencies.

## 15. Testing strategy

- Interface tests: backend identity, display name, version, availability,
  capability reporting (including that future capabilities are unset), registry
  registration/discovery/selection, duplicate rejection, default selection.
- Integration tests: existing ffprobe and FFmpeg probing preserved through
  `probe_service_test.cpp`, `ffmpeg_backend_test.cpp`, `probe_process_test.cpp`
  (unchanged).
- The backend architecture test (`backend_test.cpp`) exercises `MediaBackend`
  adaptors and `MediaBackendRegistry` without requiring ffprobe to be installed.
- FFmpeg-disabled builds remain functional.
- Public interfaces do not require FFmpeg or Qt headers.

Tests live in `tests/media/backend_test.cpp` and run in the existing
`keymist_media_tests` executable (no duplicate test target).

## 16. Practical example: adding a new backend

1. Create a class deriving from `MediaBackend` (and `ProbeBackend` if it
   performs probing), implementing `identifier()`, `displayName()`, `version()`,
   `availability()`, `capabilities()`, `probe()`, and `probeBackend()`.
2. Keep all backend-specific headers/types in the backend's module; do not
   expose FFmpeg or other library types through `MediaBackend`.
3. Set capability bits only for operations actually implemented.
4. Register it with a `MediaBackendRegistry`:
   ```cpp
   MediaBackendRegistry registry;
   registry.registerBackend(std::make_unique<MyBackend>());
   registry.setDefaultBackend("my-backend");
   auto *backend = registry.defaultBackend();
   auto result = backend->probe(request, token);
   ```
5. Add the backend's sources to `keymist_media` and tests to
   `keymist_media_tests`.

## 17. Implemented vs planned

Implemented:

- `MediaBackend` interface, `MediaBackendCapabilities`, `BackendAvailability`.
- `MediaBackendRegistry` (registration, discovery, explicit default selection).
- `FfprobeMediaBackend` and `FfmpegMediaBackend` adaptors.
- Capability model with future operations deliberately unset.
- Tests; documentation.
- Existing `ProbeBackend`/`ProbeService`/`FfprobeBackend`/`FfmpegBackend`
  preserved; default backend unchanged.

Planned (not implemented):

- Video decoding, audio decoding, preview, playback, audio output, rendering,
  encoding, filtering, thumbnail extraction, waveform analysis, hardware
  acceleration.
- Operation contracts for the above; decoder/playback/rendering pipelines.
- Wiring `MediaBackendRegistry` into `Application.cpp` backend selection.

## 18. Related documents

- `docs/media/FFMPEG_INTEGRATION.md` — native FFmpeg technical integration.
- `docs/licensing/FFMPEG_POLICY.md` — FFmpeg licensing and redistribution gate.
- `docs/licensing/FFMPEG_CONFIGURATION.md` — FFmpeg configure profiles.
- `docs/architecture/MEDIA_PROBING.md` — probe model, service, caching.
- `docs/architecture/OWNERSHIP_AND_THREADING.md` — ownership and threading.
