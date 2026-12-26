# Native FFmpeg integration

**Status:** native FFmpeg metadata probing is implemented behind the opt-in
`KEYMIST_ENABLE_FFMPEG` CMake option (`OFF` by default). The default probe
backend remains the external `ffprobe` adapter. FFmpeg-enabled builds and tests
have been verified locally on Windows/MSVC with a development-only FFmpeg 9.1
shared build; Linux verification is configured for CI with Ubuntu 24.04
FFmpeg 6.1.1 packages but has not yet run. **Official redistribution of a
Keymist binary that links or bundles FFmpeg remains blocked** until the Keymist
license is finalized and the distribution requirements in
[`docs/licensing/FFMPEG_POLICY.md`](../licensing/FFMPEG_POLICY.md) are satisfied.

This document describes the technical integration: architecture, dependencies,
build configuration, probing pipeline, ownership, errors, cancellation,
threading, testing, platform deployment, and what is deliberately not
implemented. Licensing policy remains in
[`docs/licensing/FFMPEG_POLICY.md`](../licensing/FFMPEG_POLICY.md) and
[`docs/licensing/FFMPEG_CONFIGURATION.md`](../licensing/FFMPEG_CONFIGURATION.md).

## 1. Separate questions: integration, dependency use, compatibility, redistribution

These are distinct and must not be conflated:

| Question | Answer for this change |
|----------|------------------------|
| Is there a technical integration? | **Yes.** `FfmpegBackend` probes media in-process through `libavformat`, `libavcodec`, and `libavutil` when configured with `KEYMIST_ENABLE_FFMPEG=ON`. |
| Was FFmpeg used during development and testing? | **Yes.** A local Windows FFmpeg 9.1 full shared build (gyan.dev, GPL-enabled) was used for development verification only. It is not committed, downloaded by CMake, or declared an official Keymist dependency. |
| Is FFmpeg legally compatible with Keymist today? | **Not determined.** Keymist has no selected license (`LICENSE` is unchanged and still states that no license has been selected). FFmpeg's LGPL/GPL obligations depend on the exact FFmpeg build, how it is linked, and the Keymist license decision. |
| Is official redistribution approved? | **No.** FFmpeg is not bundled or shipped. Official redistribution remains blocked pending an explicit license decision and compliance verification (notices, source offer, shared-library/relinkable form, configure line, external libraries, codec patents). |
| Does shared linking alone satisfy LGPL? | **No.** Shared linking is a technical model, not a compliance conclusion. LGPL obligations for notices, license texts, source availability, and replacement/relinking still require a deliberate compliance package. |
| Are codec patents/royalties addressed? | **No.** Codec patent obligations are independent of copyright licensing and are not evaluated or discharged by this work. |
| Are FFmpeg binaries vendored or fetched? | **No.** The repository contains no FFmpeg source, headers, libraries, or executables. CMake never downloads FFmpeg. |

## 2. Dependency selection and linked libraries

- **Minimum supported version:** FFmpeg 6.0 (libavformat ABI major 60). The
  source has compatibility branches for FFmpeg 6.x–7.x
  (`av_stream_get_side_data`) and FFmpeg 8.x–9.x (`coded_side_data` /
  `av_packet_side_data_get`).
- **Version exercised locally:** FFmpeg 9.1, gyan.dev full shared development
  build (`avformat` 63.16.100, `avcodec` 63.24.100, `avutil` 61.19.100),
  Windows/MSVC. This build is GPL-enabled and is **development-only**; it is not
  an approved redistribution profile.
- **Version configured for CI:** Ubuntu 24.04 `noble` distribution packages
  `libavformat-dev`, `libavcodec-dev`, `libavutil-dev` version
  `7:6.1.1-3ubuntu5` (FFmpeg 6.1.1, libavformat ABI major 60), installed as
  ordinary distribution packages. This exercises the older ABI branch and is
  for technical validation only; the distribution build's configure flags have
  not been audited for Profile A, and it is not a declaration of an official
  redistributable FFmpeg source.
- **Libraries linked by `keymist_media`:** `FFmpeg::avformat`,
  `FFmpeg::avcodec`, `FFmpeg::avutil` only. `libswscale`, `libswresample`,
  `libavfilter`, `libavdevice`, and `libpostproc` are not required and are not
  linked.
- **No hardware acceleration dependencies.** No CUDA/NVDEC/NVENC, Intel Media
  SDK/Quick Sync, VAAPI, or Vulkan SDK is used. Software baseline only. Hardware
  acceleration is future work requiring separate licensing and architecture
  review.
- **No vendored FFmpeg headers.** FFmpeg headers are included only by private
  implementation files in `src/media/src/ffmpeg/` and
  `src/media/src/probe/FfmpegBackend.cpp` (and by the FFmpeg-only internal RAII
  test). No FFmpeg type appears in a public Keymist header. `keymist_core` and
  `keymist_media` remain Qt-independent; FFmpeg-enabled tests run with
  `KEYMIST_BUILD_APP=OFF`.

## 3. CMake configuration

### 3.1 Options

| Option / variable | Default | Meaning |
|-------------------|---------|---------|
| `KEYMIST_ENABLE_FFMPEG` | `OFF` | Enables discovery, linking, and FFmpeg test sources. With `OFF`, builds behave as before and no FFmpeg headers or libraries are needed. |
| `KEYMIST_FFMPEG_ROOT` | empty | Optional installation prefix (containing `include/`, `lib/`, and on Windows `bin/`). Also honored: `FFmpeg_ROOT`, `FFMPEG_ROOT` (CMake or environment), `CMAKE_PREFIX_PATH`, and pkg-config search directories. |
| `KEYMIST_FFMPEG_PROFILE` | `profile-a` | Existing policy selector cache variable from the earlier configuration-policy commit. It is declared for configuration policy and does not make a build redistributable. |
| `KEYMIST_FFMPEG_MIN_VERSION` | `6.0` (in `cmake/Dependencies.cmake`) | Minimum FFmpeg release accepted by `find_package`. |

FFmpeg discovery is not gated on `KEYMIST_BUILD_APP`, so FFmpeg-enabled media
tests can be built and run on machines without Qt using
`-DKEYMIST_BUILD_APP=OFF`.

### 3.2 Discovery and validation (`cmake/FindFFmpeg.cmake`)

`cmake/Dependencies.cmake` calls
`find_package(FFmpeg 6.0 QUIET COMPONENTS avformat avcodec avutil)` and fails
configuration with an actionable message (`Reason: ...`, missing components,
and how to point at a valid prefix or disable FFmpeg) when discovery fails.
`FindFFmpeg.cmake`:

- locates `libavformat/avformat.h`, `libavcodec/avcodec.h`, and
  `libavutil/avutil.h`;
- reads the header ABI macros (`LIBAVFORMAT/LIBAVCODEC/LIBAVUTIL_VERSION_*`)
  and rejects unparseable or pre-6.0 headers;
- composes the FFmpeg version from `libavutil/ffversion.h` when present, or
  derives a conservative major version from the libavformat ABI major;
- locates the shared/import libraries (`avformat`, `avcodec`, `avutil`);
- on Windows, locates `avformat-<major>.dll`, `avcodec-<major>.dll`, and
  `avutil-<major>.dll` and rejects a directory whose DLLs do not match the
  header ABI (no silent mixing of headers and binaries);
- on MSVC, rejects MinGW-style `.dll.a` / `.so` libraries;
- rejects unsupported requested components and any component missing from the
  required set;
- exposes `FFmpeg::avutil`, `FFmpeg::avcodec`, and `FFmpeg::avformat` shared
  imported targets carrying include directories, Windows `IMPORTED_IMPLIB` and
  `IMPORTED_LOCATION`, or Linux `IMPORTED_LOCATION`, plus the dependency chain
  `avformat -> avcodec -> avutil`.

`keymist_media` links only those imported targets and compiles with the private
definition `KEYMIST_HAS_FFMPEG=1`. No hardcoded machine paths exist in the
repository. `FindFFmpeg.cmake` never downloads anything.

### 3.3 Configure warning

When FFmpeg is enabled, `Dependencies.cmake` prints the discovered version/ABI
and a status message stating that official redistribution is still blocked
pending the Keymist license decision and Profile A compliance verification.

### 3.4 Disabled builds

With `KEYMIST_ENABLE_FFMPEG=OFF`, `FfmpegBackend` still compiles as a stub:
`probe()` returns `ProbeFailureKind::BackendUnavailable`,
`FfmpegBackend::version()` reports `"unavailable"`, and `runtimeInfo()` reports
`Availability::Disabled` with `compiledIn == false`, `available == false`, and
empty library information. Existing external `ffprobe` behavior and tests are
unchanged.

## 4. Architecture

| File | Role |
|------|------|
| `src/media/include/keymist/media/ffmpeg/FfmpegRuntime.h` | Public, FFmpeg-type-free runtime API: `Availability`, `LibraryInfo`, `RuntimeInfo`, `runtimeInfo()`, `ensureRuntimeInitialized()`, `ErrorCategory`, `classifyError()`, `describeError()`. |
| `src/media/src/ffmpeg/FfmpegRuntime.cpp` | Runtime version/library reporting, compile-time vs runtime ABI check, one-time logging bridge, thread-local last-error capture, error classification and `av_strerror` description; disabled-build stubs. |
| `src/media/src/ffmpeg/FfmpegRuntimeInternal.h` | Internal-only helpers shared with the backend (last error log, log bridge access), no public FFmpeg types. |
| `src/media/src/ffmpeg/FfmpegRaii.h` | Internal move-only RAII wrappers for FFmpeg resources. |
| `src/media/include/keymist/media/probe/FfmpegBackend.h` | Public native `ProbeBackend` implementation contract (no FFmpeg types). |
| `src/media/src/probe/FfmpegBackend.cpp` | Native probing pipeline, metadata extraction, error translation, cancellation/timeout handling; disabled-build stub. |
| `src/media/src/probe/ProbeNormalizationSupport.h/.cpp` | Shared normalization/assembly rules used by both the native backend and the ffprobe JSON normalizer (no duplicated metadata model). |
| `src/media/src/probe/ProbeNormalizer.cpp` | External `ffprobe` JSON parser/normalizer; delegates final assembly and validation to `ProbeNormalizationSupport`. |
| `src/media/include/keymist/media/probe/ProbeBackend.h` | Extended with request `maxStreams` (default 256) and an optional pre-normalized `ProbeBackendResponse::media`. |
| `src/media/src/probe/ProbeService.cpp` | Existing worker/async infrastructure. When a backend returns `media`, the service enforces stream limits and stream validity, replaces file identity, backend identifier/version, depth, and `probedAt` with its own trusted observations, and caches the result through the existing cache path. JSON-based backends still go through `normalizeFfprobeJson`. |

The existing `ProbeBackend`, `ProbeService`, and `FfprobeBackend` interfaces are
preserved. `Application.cpp` still constructs `FfprobeBackend` as the default;
the native backend is not silently selected.

### 4.1 Runtime and logging

- No deprecated FFmpeg global init APIs are used (no `av_register_all`,
  `avcodec_register_all`, or `av_lockmgr_register`).
- `runtimeInfo()` reports plain Keymist-owned values: availability, compile
  flag, logging-bridge state, runtime version string, license/configuration
  strings from FFmpeg, and per-library names, human-readable versions, and
  compile-time vs runtime ABI major/minor/micro.
- Availability becomes `Unavailable` (or runtime setup returns false) if the
  runtime library major does not match the header major used to compile Keymist.
- The one-time logging bridge uses `std::call_once`, installs a rate-limited
  callback via `av_log_set_callback`, and sets a warning-level default via
  `av_log_set_level`. FFmpeg messages are forwarded through Keymist logging at a
  reduced rate; the most recent FFmpeg error text is captured per thread for
  diagnostic detail. Logging is not flooded per packet/stream.

## 5. RAII and ownership

All wrappers are move-only, release through the matching FFmpeg cleanup
function, leave moved-from objects empty, and tolerate empty/partially
initialized states:

| Wrapper | Owns | Release |
|---------|------|---------|
| `FormatContext` | `AVFormatContext` | `avformat_close_input()` when opened; `avformat_free_context()` when allocated but never opened. A failed `avformat_open_input()` frees the context per FFmpeg contract, so the wrapper is left empty. |
| `CodecContext` | `AVCodecContext` | `avcodec_free_context()` |
| `Dictionary` | `AVDictionary` | `av_dict_free()` |
| `Packet` | `AVPacket` | `av_packet_unref()` then `av_packet_free()` |
| `Frame` | `AVFrame` | `av_frame_unref()` then `av_frame_free()` |
| `BufferRef` | `AVBufferRef` | `av_buffer_unref()` |

Each probe allocates its own `AVFormatContext`, options dictionary, and
interrupt state on the stack of the worker call; nothing is shared between
concurrent probes. The backend itself holds only a mutex-protected cached
version string. FFmpeg contexts are never accessed concurrently by multiple
threads.

## 6. Native probing pipeline

1. `ProbeService` validates the path, timeout, and options before dispatching to
   the existing bounded worker pool; no new scheduler or detached thread is
   introduced.
2. `FfmpegBackend::probe()` validates the request (non-empty path, regular
   readable file, positive timeout, positive stream limit within the service
   limit, supported depth), checks runtime availability, resolves an absolute
   path, and converts it to UTF-8 for FFmpeg.
3. `FormatContext::allocate()` creates a context with an interrupt callback
   whose opaque state contains the cancellation token pointer and deadline.
   The state lives on the stack only for the open/stream-info lifetime.
4. Probe options bound container inspection: `probesize` = 2 MiB and
   `analyzeduration` = 2,000,000 µs (2 s).
5. `avformat_open_input()` opens the file. It does not trust the file
   extension; FFmpeg's own format probing selects the demuxer and reports the
   detected input format name/display name.
6. Zero streams are rejected as `NoStreams`; exceeding `maxStreams` is rejected
   as `ResourceExhausted` (checked both before and after stream-info reading,
   and again by the service for pre-normalized responses).
7. `avformat_find_stream_info()` runs once with the bounded options. Probing is
   header/stream-info inspection only: it does not read every packet and does
   not decode frames or audio samples.
8. Streams, tags, and side data are read from the opened context. Then the
   context is released through RAII (`avformat_close_input`). No FFmpeg object
   escapes the call.
9. Extracted plain metadata is assembled through the shared normalization
   rules (`ProbeNormalizationSupport`) into `ProbedMedia` with
   `ProbeBackendResponse::media`. `ProbeService` then overwrites trusted file
   identity, backend identifier/version, depth, and `probedAt`, and caches the
   result with the existing cache rules.

## 7. Metadata conversion

The native path produces the same Keymist media model as the JSON normalizer;
there is no second metadata model. Final classification, category selection,
image metadata, validation, warning ordering, and assembly are shared in
`ProbeNormalizationSupport`.

- **Container:** format identifier and display name from the detected
  `AVInputFormat`; file extension is derived from the requested path, not from
  FFmpeg format guessing. Container duration/size/bitrate/start-time are mapped
  into Keymist units where present.
- **Streams:** video, audio, subtitle, data, attachment, and unknown stream
  types are mapped with original stream index and codec identifier/long name.
  Language and title tags are preserved when they are usable, bounded,
  control-free text. Attachment/data streams are reported as metadata only.
- **Video:** resolution, sample aspect ratio, nominal (`r_frame_rate`) and
  average (`avg_frame_rate`) frame rates as exact rationals, exported frame
  rate and constant/variable frame-rate classification (`frameRateMode`),
  stream timebase as an exact rational seconds-per-tick value, duration,
  bitrate, pixel format name, bit depth, scan/field order, color range, matrix
  coefficients, and color primaries/transfer colorimetry. Orientation comes
  from the display-matrix side data (or the legacy rotate tag); FFmpeg's
  counter-clockwise display rotation is converted to Keymist's clockwise
  orientation. Bit depth prefers `bits_per_raw_sample`, then for software video
  the pixel-format component depth, then audio `bits_per_coded_sample`; it is
  omitted when unavailable rather than guessed.
- **Audio:** sample rate, channel count, channel layout mapped to Keymist
  `ChannelLayout` (mono, stereo, 5.1, etc.; unknown layouts are preserved only
  as far as Keymist types allow), sample format name, bit depth, timebase,
  duration, and bitrate.
- **Timestamps and durations:** start time, duration, and timestamp ranges are
  converted from stream/container timebases using exact rational math with
  overflow-safe divisibility checks; inexact conversions record a warning and
  never silently substitute a guessed value. Files with no reported duration
  keep `duration` absent; a stream/container start time other than zero yields
  an exact timestamp range.
- **Images:** image classification and image metadata follow the same shared
  rules as the JSON path (single video stream without audio, image demuxer or
  single-frame BMP/etc. handling, alpha inferred from pixel format only).
- **Missing/invalid metadata:** absent fields stay `std::nullopt`; invalid or
  unusable values are skipped with the shared warning codes
  (`MissingField`, `InvalidField`, `UnsupportedValue`,
  `DurationFromStream`, `InexactTime`, etc.) rather than replaced with invented
  values.

## 8. Errors, cancellation, and timeouts

FFmpeg error codes are translated by `FfmpegRuntime` and `FfmpegBackend` into
Keymist `ProbeFailure` values; FFmpeg error text comes from `av_strerror()`
(and the thread-local captured log), sanitized and bounded in diagnostics. No
FFmpeg type appears in the public API.

| FFmpeg condition / error category | Keymist probe failure kind |
|-----------------------------------|----------------------------|
| No error / unknown internal code | `BackendFailure` |
| Internal FFmpeg bug (`AVERROR_BUG`, `AVERROR_UNKNOWN`) | `InternalFailure` |
| Invalid data, corrupt stream (`AVERROR_INVALIDDATA`, `EINVAL`) | `CorruptMedia`, or `TruncatedMedia` when FFmpeg diagnostics indicate truncation/EOF/partial data/missing `moov` |
| End of file during container/stream-info parsing | `TruncatedMedia` |
| Unsupported format / demuxer / codec (`AVERROR_DEMUXER_NOT_FOUND`, `AVERROR_DECODER_NOT_FOUND`, `AVERROR_STREAM_NOT_FOUND`) | `UnsupportedFormat` |
| Missing FFmpeg (disabled build) | `BackendUnavailable` |
| `ENOENT` / `ENOTDIR` | `FileNotFound` |
| `EACCES` / `EPERM` | `AccessDenied` |
| Other I/O error (`EIO`, etc.) | `FileReadFailed` |
| `ENOMEM` or stream/output limit exceeded | `ResourceExhausted` |
| `AVERROR_EXIT` or cancellation requested | `Cancelled` |
| Deadline expired / `ETIMEDOUT` | `BackendTimeout` |
| Opened container with zero streams | `NoStreams` |
| Invalid request (empty path, directory, zero timeout/stream limit, bad depth) | `InvalidRequest` |

Cancellation and timeout are wired into FFmpeg through
`AVFormatContext::interrupt_callback`. The callback checks the existing
`ProbeCancellationToken` and a steady-clock deadline on each FFmpeg poll. The
state is stack-owned by the probe call, keeps no pointer after the call
returns, and does not detach threads. A pre-cancelled token fails before open;
a cancellation or deadline reached during open/stream-info produces
`Cancelled` or `BackendTimeout`. Without FFmpeg support (disabled build), the
backend returns `BackendUnavailable` and does not touch the filesystem.

## 9. Threading and performance

- `FfmpegBackend::probe()` is synchronous, as required by `ProbeBackend`.
  Asynchronous batches, worker threads, cancellation sources, caching, and
  shutdown remain entirely in the existing `ProbeService`.
- Each probe uses independent `AVFormatContext` and options state; no mutable
  FFmpeg context is shared or unlocked across threads. Only the one-time log
  bridge and cached runtime snapshot are process-global and are synchronized
  (`std::call_once`, mutex, atomics).
- Bounded by default: 5 s per-file timeout, 2 MiB `probesize`, 2 s
  `analyzeduration`, 256 streams default (configurable up to the service's
  4096 limit). Probe latency and memory stay modest on low-to-mid hardware.
- No decoding, no frame buffers, no thread pool inside FFmpeg, no speculative
  caching beyond the existing `ProbeService` cache, and no full-file scans for
  metadata.

## 10. Decoder boundary and deliberately unimplemented scope

Metadata probing does not need a decoder and does not open one. The internal
RAII layer includes move-only `CodecContext`, `Packet`, `Frame`, and `BufferRef`
wrappers with tests because those are the actual FFmpeg resources a future
decode boundary will own; the current code does not call
`avcodec_find_decoder`/`avcodec_open2`/`avcodec_send_packet`/`avcodec_receive_frame`
for probing and has no speculative decoder framework.

Not implemented: preview, thumbnails, waveforms, playback, audio output,
demuxing/decoding for render, seeking, export, transcoding, proxies, filtering,
hardware acceleration, chapter/program mapping, network/URL inputs, GPU
upload, or persistence. These require separate design and licensing review.

## 11. Tests and local verification

FFmpeg-specific tests are compiled into the existing `keymist_media_tests`
target when `KEYMIST_HAS_FFMPEG` is ON; no duplicate test target is created.
The disabled build still compiles and runs the disabled-runtime and stub
backend checks. Fake-`ffprobe` process tests remain unchanged and still run.

| Test file | Coverage |
|-----------|----------|
| `tests/media/ffmpeg_backend_test.cpp` | Runtime linked version/library/availability reporting (FFmpeg), error classification and `av_strerror` translation, disabled runtime/backend behavior, stable backend identifier/version, probing video-only MP4, audio-only M4A, A/V MP4, multi-stream MKV with tags and subtitle stream, rich MKV (FFV1, 4:3 SAR, BT.709 matrix/primaries/transfer/range, progressive, 1/1000 timebase, display rotation), raw M4V (no duration, nominal vs average rate, VFR classification, 1/1200000 timebase), BMP still image, misnamed `.dat` container detection, late-start exact timestamp range, 5.1 channel layout, invalid/empty/corrupt/truncated files, invalid requests and missing file, stream-limit exhaustion, pre-cancelled token, 24× repeated open/close cycles, and concurrent async batch probes on two workers. |
| `tests/media/ffmpeg_raii_test.cpp` | Compile-time move-only/copy-deletion assertions and runtime ownership transfer/reset/empty behavior for `FormatContext`, `CodecContext`, `Dictionary`, `Packet`, `Frame`, and `BufferRef`; failed `avformat_open_input` leaves the wrapper empty; dictionary set/get; buffer data access. |
| Existing media tests | JSON normalizer, shared normalization, cache, service, process, error, and integration tests continue to pass, including the shared `ProbeNormalizationSupport` refactor. |

### 11.1 Synthetic test fixtures

`tests/media/fixtures/ffmpeg/` contains 14 tiny synthetic files plus
`generate_fixtures.ps1` and `README.md` documenting origin and per-file
construction. They were generated with FFmpeg's `lavfi` `testsrc2`/`sine`
sources or deterministic byte modifications of those files; they contain no
third-party copyrighted media and are dedicated to the public domain under
CC0 1.0 (only those fixtures, not the repository). They are not installed or
shipped.

### 11.2 Local verification results and limits

Environment: Windows 10 (19045), MSVC 19.44.35230.0, CMake, Visual Studio 2022
generator, no Qt installed, no Linux/GCC/Clang toolchain. The FFmpeg-enabled
builds were pointed at the local development FFmpeg 9.1 shared build via
`KEYMIST_FFMPEG_ROOT`, and its `bin` directory was placed on `PATH` so the test
executables and build-time GoogleTest discovery could load the versioned DLLs.

| Configuration | Command / preset | Result |
|---------------|------------------|--------|
| FFmpeg-enabled Debug, `KEYMIST_BUILD_APP=OFF` | `build/windows-msvc-debug-ffmpeg`, FFmpeg 9.1 shared | Configured (`FFmpeg 9.1`, ABI 63.16.100 / 63.24.100 / 61.19.100), built all targets, `ctest` **684/684 passed**; `keymist_media_tests` **132/132 passed** (26 FFmpeg runtime/backend/disabled + RAII tests included). |
| FFmpeg-enabled Release, `KEYMIST_BUILD_APP=OFF` | `build/windows-msvc-release-ffmpeg`, FFmpeg 9.1 shared | Built all targets, `ctest` **684/684 passed** (includes `keymist_media_tests` 132/132). |
| FFmpeg-disabled Debug, `KEYMIST_BUILD_APP=OFF` | `build/windows-msvc-debug` | `ctest` **659/659 passed**; `keymist_media_tests` **107/107 passed** including the disabled-runtime test (`FfmpegRuntimeDisabled`). |
| FFmpeg-disabled Release, `KEYMIST_BUILD_APP=OFF` | `build/windows-msvc-release` | `ctest` **659/659 passed**. |
| Linux GCC Debug, FFmpeg 6.1.1 | GitHub Actions job `FFmpeg-enabled Linux GCC Debug` (see section 12) | Configured for CI; **not yet run locally** (no Linux/GCC environment). |
| Qt-enabled application with FFmpeg | — | Not verified locally (Qt not installed); the FFmpeg integration is independent of Qt and builds with `KEYMIST_BUILD_APP=OFF`. |
| Sanitizers (ASan/UBSan) | — | Not run locally (Windows/MSVC environment); available in Linux CI only if separately configured. |

Honest limits: Linux/GCC/Clang compilation and runtime against FFmpeg 6.1.1
have not been verified in this environment; the FFmpeg-enabled CI job is the
first planned verification. The FFmpeg 6.x source branches (`av_stream_get_side_data`)
are therefore compile-checked only by CI, not locally. Local FFmpeg 9.1 DLLs
must be on `PATH` for test execution; they are not copied into the repository or
build tree.

## 12. CI

`.github/workflows/ci.yml` preserves the existing required Windows MSVC /
Linux GCC / Linux Clang matrix unchanged and adds a dedicated FFmpeg-enabled
job: **FFmpeg-enabled Linux GCC Debug** on `ubuntu-24.04`.

- Installs `g++`, `ninja-build`, `pkg-config`, and pinned Ubuntu `noble`
  packages `libavformat-dev`, `libavcodec-dev`, `libavutil-dev` at version
  `7:6.1.1-3ubuntu5` (set as the job's `FFMPEG_APT_VERSION`).
- Verifies the installed package version with `dpkg-query` and shows toolchain
  versions.
- Configures with the existing `linux-gcc-debug` preset plus
  `-DKEYMIST_BUILD_APP=OFF -DKEYMIST_ENABLE_FFMPEG=ON` (no Qt install needed).
- Builds with the preset (FFmpeg headers/libs validated by
  `FindFFmpeg.cmake`) and runs the full CTest suite with
  `ctest --preset linux-gcc-debug --output-on-failure`, which includes
  `keymist_media_tests` with the FFmpeg tests and synthetic fixtures.
- Does not download prebuilt FFmpeg binaries from an unverified third party and
  does not install floating versions. Pinning to the Ubuntu package version
  means a distribution update requires deliberate review of this variable.
- This job tests technical integration only; it does not approve redistribution
  of Ubuntu's FFmpeg build and does not claim Profile A compliance.

The job's actual CI status after pushing is reported in the change report; it
cannot be executed in the local Windows-only environment.

## 13. Platform runtime deployment review

**Scope:** deployment review only. Keymist does not bundle, copy, install, or
redistribute FFmpeg libraries or binaries, and no cross-machine deployment is
claimed.

### Windows

- `FindFFmpeg.cmake` links against MSVC-compatible `.lib` import libraries and
  validates that `avformat-<major>.dll`, `avcodec-<major>.dll`, and
  `avutil-<major>.dll` in the prefix's `bin/` match the header ABI. The local
  gyan.dev build uses these version-suffixed DLL names and import `.lib` files.
- The test and application executables resolve FFmpeg DLLs at process start via
  the standard Windows DLL search order (the directory of the executable, then
  `PATH`). In this verification, the FFmpeg `bin` directory is on `PATH` for
  both the build (GoogleTest discovery runs the test executable after link) and
  test execution. Without it, the executable fails to start with
  `0xc0000135` (DLL not found). No Keymist build rule copies these DLLs.
- Import-library/toolchain consistency matters: a MinGW `.dll.a` build is
  rejected by `FindFFmpeg.cmake` for MSVC. Runtime DLL bits (x64), configuration
  (Debug/Release CRT), and FFmpeg build must come from one matching build;
  mixing DLLs from another FFmpeg build or an incompatible CRT is unsupported.
- Any bundled release would still need its transitive FFmpeg/third-party DLLs
  and notices accounted for; that is not done here and remains blocked by
  redistribution policy.

### Linux

- `FindFFmpeg.cmake` uses headers and `libavformat.so` / `libavcodec.so` /
  `libavutil.so` from the system or a prefix (pkg-config directories and
  standard paths, or `KEYMIST_FFMPEG_ROOT`/`CMAKE_PREFIX_PATH`). The imported
  target's `IMPORTED_LOCATION` is the discovered library file; the linker
  records the FFmpeg SONAME (for example `libavformat.so.60`).
- At test/runtime, the dynamic loader uses the normal system search path
  (`/usr/lib/x86_64-linux-gnu` etc.) and cache. For a non-system prefix, the
  loader path must be supplied through `LD_LIBRARY_PATH` or an rpath mechanism
  by whoever deploys the binary. No rpath or bundled `.so` deployment is added
  by this change.
- System packages must match the headers used at build time (same FFmpeg
  version/ABI). Mixing headers from one installation with runtime libraries from
  another is not supported and cannot be fully detected at configure time;
  the runtime ABI-major check in `FfmpegRuntime` only catches major mismatches
  after loading.
- Linux shared-library discovery, packaged `.so` bundling, and distribution
  packaging are **not** verified locally and are not claimed as deployable
  cross-machine artifacts.

## 14. Licensing gates and official redistribution

- `LICENSE` is unchanged and still records that no license has been selected.
  This work does **not** approve GPL-3.0-only or any other Keymist license.
- Enabling FFmpeg in a local build is a technical build decision. It does not
  make FFmpeg an officially approved dependency, and it does not clear the
  distribution gate in `docs/licensing/FFMPEG_POLICY.md`.
- The local FFmpeg 9.1 build is GPL-enabled development tooling only and must
  not be redistributed with Keymist. The Ubuntu CI packages are used for
  technical test coverage only; their configure flags have not been audited for
  Profile A and they are not declared official dependency binaries.
- Shared linking is implemented because the existing configuration policy
  describes it as the intended model, but shared linking alone does not satisfy
  LGPL. Before any official redistribution: finalize Keymist's license, pick
  the FFmpeg version/source, verify its configure line and enabled external
  libraries against Profile A, assemble FFmpeg license texts and notices,
  provide source/relinking compliance as required, review codec patents, and
  update `THIRD_PARTY_NOTICES.md` and `licenses/third_party/`.
- No FFmpeg binaries or sources have been added to the repository or release
  artifacts by this change.

## 15. Remaining work

- Run the FFmpeg-enabled Linux CI job against FFmpeg 6.1.1 and fix any 6.x-only
  compile or fixture/runtime differences.
- Verify FFmpeg-enabled release builds and, where a Qt environment is
  available, the Qt-enabled application build (the default `ffprobe` backend
  remains wired in `Application.cpp`).
- Exercise cancellation/timeout while FFmpeg is actually blocked in I/O on a
  slow or network-like input (current tests cover pre-cancelled tokens,
  validation, repeated/concurrent probes, and service-level cancellation with
  the existing fake backend; deterministic mid-probe cancellation of a local
  tiny fixture is timing-dependent).
- Run sanitizers (ASan/UBSan) on Linux with FFmpeg enabled.
- Decide whether a future non-default application setting may select the native
  backend; no silent switch is made here.
- Preview, playback, audio output, render, decode/seek, thumbnails, waveforms,
  export, and hardware acceleration remain unimplemented and out of scope.
- Legal/licensing decision for redistributing FFmpeg-linked Keymist is still
  required before official releases.

## 16. Related documents

- [`docs/licensing/FFMPEG_POLICY.md`](../licensing/FFMPEG_POLICY.md) —
  authoritative FFmpeg policy and redistribution gate.
- [`docs/licensing/FFMPEG_CONFIGURATION.md`](../licensing/FFMPEG_CONFIGURATION.md) —
  Profile A configure arguments and verification status.
- [`docs/architecture/MEDIA_PROBING.md`](../architecture/MEDIA_PROBING.md) —
  probe model, service, caching, and external `ffprobe` backend.
- [`docs/architecture/OWNERSHIP_AND_THREADING.md`](../architecture/OWNERSHIP_AND_THREADING.md) —
  ownership and threading rules.
- [`tests/media/fixtures/ffmpeg/README.md`](../../tests/media/fixtures/ffmpeg/README.md) —
  fixture origin, license dedication, regeneration, and manifest.
