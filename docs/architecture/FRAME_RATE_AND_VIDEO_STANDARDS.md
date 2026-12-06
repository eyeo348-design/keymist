# Frame rate and video standards

## 1. Purpose

`keymist::core::video` provides exact, Qt-independent video format
representation for Keymist. It answers a different question from the timebase
system:

- **What is this video?** A format describes picture dimensions, exact frame
  rate, scan metadata, pixel shape, and a lightweight colorimetry reference.
- **What does the project use?** A sequence configuration describes project
  settings.
- **What does the source actually contain?** Source metadata describes the media
  and its frame-rate mode without becoming a project setting.

The module is deterministic value code. It does not decode, encode, render,
play back, deinterlace, convert frames, manage codecs or containers, produce
timecode, or serialize projects. It adds no target and no third-party
dependency; everything is part of the existing `keymist_core` static library.

## 2. Scope and non-goals

In scope:

- Exact rational frame rates, including `24000/1001`, `30000/1001`,
  `60000/1001`, and `120000/1001`.
- Built-in and custom resolutions, display aspect ratios, and pixel aspect
  ratios.
- Progressive, interlaced, and progressive-segmented-frame (PsF) metadata.
- Built-in presets with stable IDs, and custom presets with UUID identity.
- Validation, capability assessment, and source-versus-sequence comparison.
- Deterministic GoogleTest coverage.

Out of scope:

- Video decode, encode, or playback.
- FFmpeg or any media framework.
- Frame conversion, duplication, interpolation, or deinterlacing algorithms.
- Codec and container management.
- Timecode display or drop-frame arithmetic.
- Full color management, transfer functions, or HDR processing.
- Project creation UI or project serialization.

## 3. Headers and layout

| Header | Contents |
| --- | --- |
| `keymist/core/video/VideoResolution.h` | `VideoResolution` and common factories. |
| `keymist/core/video/AspectRatio.h` | `AspectRatio` and `PixelAspectRatio`. |
| `keymist/core/video/ScanMode.h` | `ScanMode`, `FieldOrder`, `VideoScan`, and exact field rates. |
| `keymist/core/video/VideoFormat.h` | `Colorimetry`, `FrameRateMode`, `VideoFormat`, and `SourceVideoInfo`. |
| `keymist/core/video/VideoStandards.h` | Built-in frame-rate, resolution, and profile catalogs plus label helpers. |
| `keymist/core/video/VideoCapabilities.h` | `VideoCapabilities`, `CapabilityStatus`, and `CapabilityAssessment`. |
| `keymist/core/video/VideoPreset.h` | `CustomVideoPreset` and the in-memory `VideoPresetLibrary`. |
| `keymist/core/video/SequenceConfig.h` | `SequenceConfig`, `SourceCompatibility`, and conversion-strategy metadata. |
| `keymist/core/video/VideoSystem.h` | Convenience header including the complete system. |

Public headers live in `src/core/include/keymist/core/video/`. Implementations
live in `src/core/src/video/`. Tests live in `tests/core/video/` and belong to
the existing `keymist_core_tests` target. No public header includes Qt.

## 4. Terminology

- **Frame rate** — exact frames per second, stored as a positive rational.
- **Field rate** — for interlaced video, exactly twice the frame rate; otherwise
  the frame rate.
- **Resolution** — a positive pixel width and height in the raster.
- **Display aspect ratio** — the shape of the displayed picture, derived from
  raster dimensions and pixel shape.
- **Pixel aspect ratio** — the shape of one physical pixel.
- **Scan mode** — progressive, interlaced, or PsF.
- **Field order** — top-field-first or bottom-field-first for interlaced video;
  not applicable otherwise.
- **Video format** — a validated bundle of the properties above.
- **Sequence configuration** — project settings.
- **Source metadata** — media properties, including CFR/VFR/Unknown mode.
- **Capability** — whether the declared pipeline can process a valid format.

These concepts are deliberately separate. A valid format need not be supported,
and source metadata never overwrites project settings.

## 5. Exact frame rates

The module reuses `keymist::core::time::FrameRate`; it does not introduce a
second frame-rate representation. `FrameRate` stores a positive
`types::Rational` frames-per-second value, so exact fractional rates remain
exact.

High-rate factories added for this system are `rate48()`, `rate100()`,
`ntsc119_88()` (`120000/1001`), and `rate120()`. Existing factories cover
`film23_976()` (`24000/1001`), `film24()`, `pal25()`, `ntsc29_97()`
(`30000/1001`), `rate30()`, `pal50()`, `ntsc59_94()` (`60000/1001`), and
`rate60()`.

No authoritative frame rate is stored as `float` or `double`. Labels are
presentation strings only. `exactFrameRateLabel()` returns a rational form such
as `24000/1001 fps`; `frameRateDisplayLabel()` prefers a built-in display name
and otherwise falls back to the exact form.

## 6. Built-in frame-rate presets

`frameRatePresets()` returns twelve immutable entries with stable
`std::string_view` IDs separate from display names:

| ID | Rate | Categories |
| --- | --- | --- |
| `film_23_976` | `24000/1001` | Cinema |
| `film_24` | `24/1` | Cinema |
| `pal_25` | `25/1` | Cinema, StandardVideo |
| `film_48` | `48/1` | Cinema |
| `ntsc_29_97` | `30000/1001` | StandardVideo |
| `video_30` | `30/1` | StandardVideo |
| `pal_50` | `50/1` | StandardVideo |
| `ntsc_59_94` | `60000/1001` | StandardVideo |
| `video_60` | `60/1` | StandardVideo |
| `hfr_100` | `100/1` | HighFrameRate |
| `ntsc_119_88` | `120000/1001` | HighFrameRate |
| `hfr_120` | `120/1` | HighFrameRate |

Lookup by ID or by exact rate is available. IDs are never derived from display
names.

## 7. Resolutions

`VideoResolution` stores positive 32-bit signed width and height plus a 64-bit
pixel count. `fromDimensions()` rejects zero, negative, out-of-range, and
overflowing inputs with `InvalidArgument`. The type asserts only mathematical
validity; application limits belong to `VideoCapabilities`.

Named factories provide landscape (`640x360`, `1280x720`, `1920x1080`,
`2560x1440`, `3840x2160`, `2048x1080`), portrait (`360x640`, `720x1280`,
`1080x1920`), and square (`720x720`, `1080x1080`, `1440x1440`) values. Any
positive in-range custom resolution is accepted.

`resolutionPresets()` exposes eleven immutable built-in resolution presets with
stable IDs and orientation metadata. Missing presets are not a validity
restriction.

## 8. Aspect ratios and pixel aspect ratios

`AspectRatio` and `PixelAspectRatio` are distinct wrapper types over positive
`types::Rational` values. Keeping them distinct prevents a display ratio and a
pixel ratio from being passed interchangeably.

`AspectRatio` supports exact construction from a fraction or from pixel
dimensions, with named factories for `16:9`, `9:16`, `1:1`, `4:3`, `3:2`, and
`21:9`. `PixelAspectRatio` supports exact fractions and `squarePixels()`.

`VideoFormat::displayAspectRatio()` computes `(width * pixelAspectRatio) /
height` exactly and reduces the result. If the reduced ratio does not fit
`Rational`'s 32-bit components, it returns an error rather than a rounded
value. Non-square pixels are fully representable; whether they are supported is
a capability question.

## 9. Scan modes and field rate

`ScanMode` is `Progressive`, `Interlaced`, or `Psf`. `FieldOrder` is
`NotApplicable`, `TopFieldFirst`, or `BottomFieldFirst`.

`VideoScan::create()` rejects unknown enum values and invalid combinations:

- Progressive requires `NotApplicable`.
- Interlaced requires top- or bottom-field-first.
- PsF requires `NotApplicable`.

`VideoScan::fieldRate()` returns the exact field rate. Progressive and PsF return
the frame rate; interlaced returns twice the frame rate. The doubled value is
reduced before a 32-bit range check, so an otherwise representable result is not
rejected merely because of an unreduced intermediate numerator.

## 10. Colorimetry metadata

`Colorimetry` is lightweight profile metadata: `Unspecified`, `Bt709`,
`Bt2020`, `Bt2100Pq`, and `Bt2100Hlg`. `isHdrColorimetry()` identifies the two
BT.2100 HDR references for capability checks.

This is not color management. There is no transfer function, matrix, bit-depth,
or HDR processing implementation. The enum exists so presets and formats can be
described and compared without inventing a codec or container model.

## 11. Video format

`VideoFormat` bundles:

- a valid `VideoResolution`,
- a valid exact `time::FrameRate`,
- a valid `VideoScan`,
- a valid `PixelAspectRatio`,
- a known `Colorimetry` reference.

`VideoFormat::create()` validates every component. `defaultHd1080p30()` returns
1920x1080 at 30 fps, progressive, square pixels, with BT.709 metadata. The
default-constructed value is invalid so unfinished construction cannot silently
look usable.

`VideoFormat` intentionally excludes codec, container, bit depth, transfer
function detail, and source frame-rate mode. It describes a format, not a file
and not a capability.

## 12. Source media metadata

`SourceVideoInfo` pairs a `VideoFormat` with a `FrameRateMode`:

- `Constant` — the nominal rate is valid for every frame.
- `Variable` — the nominal or average rate is descriptive only; actual
  per-frame timestamps are authoritative in the media layer.
- `Unknown` — the mode could not be determined.

Source metadata is a separate type from `SequenceConfig`. It is never promoted
to project settings by implication, and project settings never rewrite source
metadata. This preserves the distinction between what the media contains and
what the project targets.

## 13. Sequence configuration

`SequenceConfig` wraps a validated `VideoFormat` as project settings.
`defaultConfig()` is 1920x1080 at 30 fps, progressive, square pixels, BT.709.
`create()` accepts a format or a set of parts. `fromProfile()` looks up a
built-in profile by stable ID.

`withFormat()` returns a new configuration and does not mutate the original. It
does not reinterpret existing timeline positions or frame indices; changing a
sequence after content exists is a future explicit migration policy.

`compareSourceToSequence()` produces a `SourceCompatibility` with an exact
frame-rate relationship plus resolution, pixel-aspect-ratio, and colorimetry
match flags. For Variable and Unknown source modes the frame-rate relationship
is `Unknown`, because a nominal or average rate is not authoritative.

`FrameRateConversionStrategy` names future strategies (`None`, `Duplicate`,
`Drop`, `Blend`, `MotionCompensated`) strictly as a boundary. No conversion
algorithm is implemented.

## 14. Built-in video profiles

`videoProfiles()` returns immutable built-in profiles with stable IDs separate
from display names. Each profile carries a validated `VideoFormat`, a display
label, and a `ProfileUsage` value (`General`, `Cinema`, `Broadcast`, `Uhd`,
`Vertical`, `Square`).

The catalog includes 1080p at 23.976, 24, 25, and 30 fps; 720p60; UHD 2160p60
with BT.2020 and BT.2100 PQ metadata; DCI 2K 24; vertical 1080x1920 at 60; and
square 1080x1080 at 30. Profiles are descriptive metadata. A profile being
listed never means the current pipeline supports it.

## 15. Custom presets and identity

`CustomVideoPreset` is a user-defined reusable configuration. Its identity is a
UUID-backed `types::VideoPresetId`; its display name is not an identity.

- `create()` generates a new UUIDv7 and validates the name and format.
- `fromStored()` reconstructs a preset with an existing non-Nil UUID for future
  persistence.
- `sameIdentity()` compares UUIDs; `hasSameConfiguration()` compares formats.
- Names are limited to 128 UTF-8 bytes, must contain a non-space character, must
  not start or end with a space, and must not contain control characters.

`VideoPresetLibrary` is an in-memory collection. It allows duplicate names,
returns all matches in insertion order, and rejects duplicate UUIDs. Renaming
and removal operate by UUID. Built-in profiles are not stored in the library.

## 16. Built-in preset protection

Built-in frame-rate, resolution, and profile catalogs are immutable static
spans. `VideoPresetLibrary` contains only custom presets. There is therefore no
operation that can overwrite or delete a built-in definition, even when a custom
preset deliberately shares a built-in display name. Tests assert that adding a
custom preset with a built-in name leaves the catalog unchanged.

## 17. Capability model

`VideoCapabilities` represents declared pipeline limits, not a hardware probe.
`CapabilityStatus` has four states so validity, support, and missing information
stay separate:

| Status | Meaning |
| --- | --- |
| `Invalid` | The format is malformed or incomplete. |
| `Supported` | The valid format is within declared limits. |
| `Unsupported` | The valid format is outside declared limits. |
| `Unknown` | Capability information is unavailable. |

`keymist01Defaults()` is deliberately conservative: maximum dimension 1920,
maximum pixel count 1920x1080, maximum 60 fps, no interlaced, no PsF, no
non-square pixels, and no HDR. Larger formats remain representable and valid;
`assess()` reports them as unsupported. `unknown()` returns `Unknown` for any
valid format. `fromLimits()` validates custom limits.

## 18. Validation model

The module keeps four distinct outcomes explicit:

1. **Invalid** — a value cannot be constructed because inputs are malformed.
2. **Valid but unsupported** — a well-formed format exceeds declared pipeline
   limits.
3. **Valid and supported** — a well-formed format is within declared limits.
4. **Unknown capability** — a well-formed format cannot be judged because
   capability information is unavailable.

All validation failures use the existing error system: `ErrorCode::InvalidArgument`,
`ErrorCategory::Core`, and module `core.video`. No new error framework, exception
policy, or logging path is introduced. Constructing an error never logs.

## 19. Timebase integration

The video system reuses `time::FrameRate` and `types::Rational` directly. Exact
frame rates integrate with `FrameRate::frameDuration()` and the timebase system
without a parallel representation. For example, `30000/1001` fps still yields
`1001/30000` seconds per frame through the existing timebase API.

`VideoScan::fieldRate()` returns `types::Rational` so field rates remain exact
and composable with existing time math. No video code stores time as a rounded
floating-point number.

## 20. Persistence and configuration

The current application configuration service
(`src/app/configuration/ConfigurationService.h`) stores scalar settings through
`QSettings`/INI. It has no complex-record or nested-preset extension point, so
this module does not introduce a second persistence framework.

Custom preset persistence is therefore **documented for future implementation**,
not implemented. When a project or application preset repository is added, it
must preserve:

- The UUID precisely, without regenerating identity on load.
- The exact rational frame rate and all format components.
- Preset names independently of identity.
- Rejection of Nil IDs, invalid names, and invalid formats on load.
- Built-in catalogs as immutable, non-persisted definitions.

Until then `VideoPresetLibrary` is in-memory only and loses its contents when
the process exits. No file format, INI key layout, or migration is invented
here.

## 21. Testing

Deterministic GoogleTest suites live in `tests/core/video/`:

- `video_resolution_test.cpp`
- `aspect_ratio_test.cpp`
- `scan_mode_test.cpp`
- `video_format_test.cpp`
- `framerate_presets_test.cpp`
- `resolution_presets_test.cpp`
- `video_profile_test.cpp`
- `sequence_config_test.cpp`
- `video_capabilities_test.cpp`
- `custom_preset_test.cpp`
- `video_system_test.cpp`

Tests cover exact fractional rates, built-in catalog identity, custom
configurations, aspect and pixel ratios, scan validation and field rates,
default and custom sequence settings, CFR/VFR/Unknown comparison, four-state
capabilities, UUID-based preset identity, duplicate names, built-in protection,
and the convenience header. Tests use no sleeping, network, GPU, real-clock
assumptions, or media files.

## 22. Future work

- A project or application preset repository with explicit schema versioning and
  migration.
- UI for selecting built-in profiles and managing custom presets.
- Project serialization that stores sequence settings and preset references.
- Frame-rate conversion algorithms behind the existing strategy enum boundary.
- Codec, container, and bit-depth metadata in a separate media module.
- Real color management and HDR processing in a dedicated color module.
- Timecode formatting and drop-frame rules in the time or media layer.

None of these are implemented in this module, and none should be inferred from
the presence of metadata enums or named strategy values.

## 23. Verification status

- **Implemented** — value types, catalogs, validation, capability assessment,
  preset identity, source comparison, and the convenience header.
- **Configured** — all headers and sources registered in the existing
  `keymist_core` target; all test files registered in `keymist_core_tests`; no
  new target.
- **Locally verified** — see the final module report for the exact build and
  CTest results obtained on the local MSVC toolchain.
- **CI verified** — not claimed unless a CI run has completed.
- **Not verified** — Linux/GCC/Clang builds, and the Qt application build when
  the local Qt development package is unavailable.
- **Documented for future implementation** — custom preset persistence, project
  serialization, conversion algorithms, codec/container metadata, color
  management, and timecode.
