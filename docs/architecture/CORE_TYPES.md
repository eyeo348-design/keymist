# Core types

## 1. Purpose

`keymist::core::types` is the small, Qt-independent value layer shared by the
rest of Keymist. It provides exact identifiers, time and rational values,
geometry, color, and a few general-purpose utilities that would otherwise be
reimplemented differently in every module.

The layer is deliberately narrow. It contains representation and validation
rules, not application behavior. It does not know about projects, media files,
timelines, rendering, audio, or the user interface.

All types live in `keymist::core::types` and are declared under
`src/core/include/keymist/core/types/`. The implementation is part of the
existing `keymist_core` static library, so no new target or dependency is
introduced. `Types.h` includes the complete set for convenience; production
code should include the specific header it uses.

## 2. Implemented types

| Header | Type | Purpose |
| --- | --- | --- |
| `Ids.h` | `ProjectId`, `MediaId`, `TrackId`, `ClipId`, `EffectId`, `KeyframeId`, `SequenceId`, `VideoPresetId` | Type-safe identifiers wrapping a UUID. |
| `uuid/Uuid.h` | `Uuid` | 16-byte RFC 9562 UUID value with parsing and formatting. |
| `uuid/UuidGenerator.h` | `UuidGenerator` | RFC 9562 UUIDv7 and UUIDv4 generation. |
| `Rational.h` | `Rational` | Exact normalized numerator/denominator value. |
| `TimeValue.h` | `TimeValue` | Exact signed editing-time value in 1/240000-second ticks. |
| `TimeRange.h` | `TimeRange` | Half-open interval `[start, end)` over `TimeValue`. |
| `Geometry.h` | `Point2D`, `Size2D`, `Rect2D` | Qt-free two-dimensional geometry using `double`. |
| `Color.h` | `Color` | 8-bit RGBA color with clamped construction. |
| `Version.h` | `Version` | Three-component `major.minor.patch` version. |
| `ByteSize.h` | `ByteSize` | Distinct exact byte count with display-only unit helpers. |

Generic media timebases, timestamps, frame rates, sample rates, and their
explicit conversions live in the separate `keymist::core::time` layer. See
[Timebase system](TIMEBASE_SYSTEM.md). Exact video formats, resolutions, aspect
and pixel ratios, scan metadata, built-in presets, custom preset identity,
sequence settings, and capability assessment live in the separate
`keymist::core::video` layer. See
[Frame rate and video standards](FRAME_RATE_AND_VIDEO_STANDARDS.md).
`types::TimeValue` remains the fixed project editing-time value.

## 3. Strong identifiers

`StrongId<Tag>` wraps one 16-byte RFC 9562 UUID, and the `Tag` parameter makes
each identifier a distinct type. The public aliases are `ProjectId`, `MediaId`,
`TrackId`, `ClipId`, `EffectId`, `KeyframeId`, `SequenceId`, and
`VideoPresetId`.

- The default value is the Nil UUID, which is reserved as the invalid/default
  state. A default-constructed identifier is invalid.
- `fromUuid()` is the only way to reconstruct an identifier from an external
  UUID. It rejects Nil with `ErrorCode::InvalidArgument` and preserves every
  other value exactly, including unknown versions or variants.
- `generate()` creates a new UUIDv7 through the central generator and returns a
  `Result`. Generation is separate from representation, so constructing,
  copying, deserializing, or restoring an identifier never creates a new value.
- There is no implicit conversion between identifier types or between an
  identifier and a UUID. Identifiers for different object kinds cannot be
  compared, assigned, or passed interchangeably.
- `uuid()` exposes the underlying value for serialization; `toString()` returns
  the canonical lowercase text.
- Equality, ordering, and `std::hash` are available.

### Identity semantics

The UUID system provides durable identity for long-lived projects:

- Existing identifiers are loaded and passed through `fromUuid()` unchanged.
  Loading never regenerates identifiers.
- Moving, trimming, reordering, or re-parenting an object does not change its
  identifier.
- Undo and redo restore stored identifiers; they do not create new ones.
- Duplicating a project should create a new `ProjectId`. Whether child IDs are
  preserved or remapped is an explicit import/duplication policy; it is never
  an automatic side effect of copying a value.
- A media asset's identity is its `MediaId`, not its filesystem path, so
  relinking a moved file keeps the same identity.

UUIDv7 values from one generator are monotonic, but this is a generation
property, not a timestamp guarantee. See
[UUID system](UUID_SYSTEM.md) for the bit layout, monotonic algorithm, secure
random sources, and persistence guidance.

## 4. Rational

`Rational` stores a normalized `std::int32_t` numerator and a positive
`std::int32_t` denominator:

- Common factors are removed.
- The denominator is always positive; the sign lives in the numerator.
- Zero is stored as `0/1`.
- `fromFraction()` rejects a zero denominator and a normalized value that does
  not fit in 32-bit components. It returns `ErrorCode::InvalidArgument`.
- `fromInteger()` creates a whole number.
- `toDouble()` exists for display and non-authoritative calculations only.
  Frame and time logic must use the exact components.

The 32-bit component limit is deliberate: cross-multiplying two values for
comparison always fits in 64 bits. This covers common frame rates such as
`24/1`, `25/1`, `30000/1001`, and `60000/1001`. Values that need a larger
normalized component are rejected instead of wrapped.

## 5. Time and ranges

### Project editing time

`TimeValue` stores an exact signed `std::int64_t` count of 1/240000-second
ticks. There are `240000` ticks per second and `240` ticks per millisecond,
exposed as `kTimeTicksPerSecond` and `kTimeTicksPerMillisecond`.

The 240 kHz timebase was chosen because it represents common video frame
durations exactly, including 24, 25, 30, 50, 60, 100, and 120 fps and the
fractional rates `24000/1001`, `30000/1001`, and `60000/1001`. It also
represents 48 kHz audio samples exactly at 5 ticks per sample.

It is not a universal media timebase. Other sample rates, arbitrary fractional
seconds, and user-entered decimal times may need explicit conversion. Any
conversion that rounds must document its rounding rule; this layer does not
hide rounding inside an implicit `double` conversion.

### Value behavior

- Negative values are allowed for relative offsets and differences.
- `fromTicks()` accepts any 64-bit value.
- `fromSeconds()` and `fromMilliseconds()` perform exact whole-unit
  multiplication and return `ErrorCode::InvalidArgument` when the result does
  not fit in 64 bits.
- Addition, subtraction, unary negation, and compound assignment saturate at
  the 64-bit limits instead of invoking signed overflow. Negating the minimum
  value saturates to the maximum value.
- Comparison is exact and ordered.
- There is no authoritative `double` timestamp and no implicit conversion from
  seconds.
- There is no implicit rescaling between ticks, seconds, frames, or audio
  samples. Any such conversion is explicit and must document its rounding.
- Generic media time uses `keymist::core::time::Timebase` and `Timestamp`.
  Converting between those values and `TimeValue` is an explicit call in
  `keymist/core/time/TimeConversion.h`; see
  [Timebase system](TIMEBASE_SYSTEM.md).

### TimeRange

`TimeRange` uses the half-open convention `[start, end)`:

- The start instant is included; the end instant is excluded.
- `fromBounds()` rejects `end < start`.
- `fromStartAndDuration()` rejects a negative duration and an end that would
  overflow the time value range.
- An empty range has `start == end` and contains no instants.
- `duration()` is `end - start` and saturates for extreme spans.
- `contains(TimeValue)` is false for an empty range.
- Set containment requires a non-empty range to fit inside the outer range. An
  empty range is contained only when its position is contained by the outer
  range, so an empty range at the outer end boundary is not contained.
- `overlaps()` is false when either range is empty. Adjacent ranges such as
  `[0, 10)` and `[10, 20)` do not overlap and share no instants.

There is no separate invalid `TimeRange` state. If construction succeeds, the
range is valid. Empty and non-empty ranges are both valid.

## 6. Geometry

Geometry uses `double` for sub-pixel layout and transform math. It is
independent of Qt and of any rendering API.

- `Point2D` stores `x` and `y`.
- `Size2D` stores `width` and `height`; it is empty when either dimension is
  less than or equal to zero.
- `Rect2D` stores a top-left corner plus size. Its edges are half-open: a point
  on the left or top edge is inside, while a point on the right or bottom edge
  is outside.
- A rectangle is empty when its width or height is less than or equal to zero.
  Negative dimensions are representable and make the rectangle empty; they are
  not silently clamped.
- `right()` and `bottom()` are only meaningful for a non-empty rectangle.
- Set containment requires a non-empty rectangle to fit inside the outer
  rectangle. An empty rectangle is contained only when its top-left corner is
  contained by the outer rectangle, so an empty rectangle on the right or bottom
  edge is not contained. `intersects()` is false when either rectangle is empty.
- Equality is exact. Callers that need tolerance must apply it themselves.

Non-finite values are not validated. Callers that can receive `NaN` or
infinity must reject or normalize them before using these types. Comparisons
follow IEEE-754, so a `NaN` coordinate never satisfies containment.

## 7. Color

`Color` stores four 8-bit unsigned RGBA components in the range 0-255. The
default is opaque black `(0, 0, 0, 255)`.

- `fromRgba()` accepts integer components and clamps each one to 0-255. Every
  resulting `Color` is valid.
- `alpha = 255` is opaque and `alpha = 0` is fully transparent.
- Equality compares all four stored components exactly.
- The type stores components only. It does not define straight versus
  premultiplied alpha, compositing, gamma, color spaces, or conversion. Those
  belong to a future color-management or rendering layer.

## 8. Utilities

Two small utilities are included because they are general, reusable, and
independent of any Keymist domain module:

- `Version` is a `major.minor.patch` triple. `parse()` accepts only the
  canonical form: three decimal unsigned 32-bit components, no sign, no
  whitespace, and no leading zeros except `0` itself. It rejects malformed
  input and overflow with `ErrorCode::InvalidArgument`. It is not a full
  semantic-version implementation: it has no pre-release or build metadata and
  compares components numerically.
- `ByteSize` is a distinct exact `std::uint64_t` byte count. It prevents byte
  sizes from being mixed with item or frame counts. `kibibytes()`,
  `mebibytes()`, and `gibibytes()` are display-only conversions; exact
  arithmetic uses `bytes()`.

Other utilities are deferred until a real consumer exists. See section 11.

## 9. Validation and error handling

Recoverable validation failures use the existing `keymist::core::errors`
system. Core value-type errors use `ErrorCode::InvalidArgument`, the `Core`
category, and the module name `core.types`; UUID errors use the module name
`core.uuid`.

- Operations that cannot fail are direct constructors or `constexpr` factories.
- Operations that can fail return `Result<T>` and never throw for ordinary
  invalid input.
- Exceptions remain reserved for programming errors, such as reading the wrong
  state from a `Result`.
- Default values are defined and useful: invalid identifiers, `0/1` rational,
  zero time, empty range at zero, empty geometry, opaque black, `0.0.0`, and
  zero bytes.

### Overflow and negative-value policy

| Type | Policy |
| --- | --- |
| `Rational` | Reject a zero denominator or a normalized component outside 32 bits. Comparison cross-products fit in 64 bits by construction. |
| `TimeValue` | Saturating arithmetic at the 64-bit limits. Scaled conversions reject overflow. Negative values are allowed. |
| `TimeRange` | Reject `end < start`, negative duration, and end overflow during construction. `duration()` saturates. |
| Geometry | `double` arithmetic; no overflow checks. Negative dimensions are allowed and make a rectangle or size empty. Non-finite input is the caller's responsibility. |
| `Color` | Clamp every channel to 0-255. |
| `Version` | Reject malformed or out-of-range components during parsing. |
| `ByteSize` | Exact unsigned 64-bit storage; display conversions use `double`. |

## 10. Design decisions

- **Value semantics.** Every type is cheap to copy and has no ownership or
  lifetime coupling. `constexpr` and `noexcept` are used where the operation
  cannot fail.
- **No Qt.** Core must remain usable by non-GUI modules and testable without a
  display server. Qt types stay in `src/ui` and `src/app`.
- **No second error framework.** The existing `Result` and `Error` types are
  reused. `std::expected` is not used because the project targets C++20.
- **No implicit identity generation.** Identifier generation is explicit, so
  copying or deserializing an identifier cannot silently create a new one.
- **Exact time.** The authoritative representation is integer ticks, not a
  floating-point timestamp. This avoids accumulation and equality problems.
- **Separate generic and project time.** `TimeValue` remains the fixed project
  editing time. `core::time::Timestamp` carries an explicit timebase for media
  and source time, and conversion between the two is an explicit call.
- **Half-open intervals.** Time ranges and rectangles use the same
  `[start, end)` convention, so adjacency is unambiguous and partitioning
  works without gaps or double-counted boundaries.
- **Small utility surface.** `Version` and `ByteSize` are included because they
  are generic and broadly useful. Larger utilities, formatting frameworks, and
  domain-specific helpers are not.

## 11. Deferred scope

The following are intentionally outside this layer:

- Distributed identity coordination, identifier registration, or a shared
  cross-process node identifier.
- Project or media serialization, including identifier text formats.
- Timeline data structures, timecode display and parsing (including
  drop-frame), variable-frame-rate indexing, and audio resampling or
  sample-rate conversion.
- Media probing, decoding, encoding, FFmpeg integration, rendering, and audio
  processing.
- Undo/redo, plugins, and effect parameter systems.
- Color management, color spaces, gamma correction, and compositing.
- Full semantic versioning with pre-release and build metadata.
- Geometry paths, regions, transforms, intersection results, and clipping.
- Localized formatting and human-readable duration or byte-size strings.

## 12. Usage examples

### Identifiers

```cpp
#include "keymist/core/types/Ids.h"

using keymist::core::types::ProjectId;

const auto project = ProjectId::generate();

if (!project)
{
    // Secure randomness or the system clock failed.
}

const auto parsed =
    keymist::core::uuid::Uuid::parse("01890c2a-7b3c-7def-8abc-0123456789ab");

if (!parsed)
{
    // Malformed persisted text.
}
else
{
    const auto restored = ProjectId::fromUuid(parsed.value());

    if (restored && project && restored.value() == project.value())
    {
        // Same identifier.
    }
}
```

### Rational frame rate

```cpp
#include "keymist/core/types/Rational.h"

const auto frameRate =
    keymist::core::types::Rational::fromFraction(30000, 1001);

if (frameRate)
{
    const auto numerator = frameRate.value().numerator(); // 30000
    const auto denominator = frameRate.value().denominator(); // 1001
}
```

### Time and ranges

```cpp
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"

using keymist::core::types::TimeRange;
using keymist::core::types::TimeValue;

const TimeValue oneSecond =
    TimeValue::fromTicks(keymist::core::types::kTimeTicksPerSecond);
const auto range =
    TimeRange::fromStartAndDuration(TimeValue::fromTicks(0), oneSecond);

if (range && range.value().contains(TimeValue::fromTicks(1)))
{
    // [0, 1 second) contains 1 tick.
}
```

### Geometry and color

```cpp
#include "keymist/core/types/Color.h"
#include "keymist/core/types/Geometry.h"

const keymist::core::types::Rect2D frame(0.0, 0.0, 1920.0, 1080.0);
const bool inside =
    frame.contains(keymist::core::types::Point2D(100.0, 200.0));

const auto accent = keymist::core::types::Color::fromRgba(0, 122, 204);
```

### Version and byte size

```cpp
#include "keymist/core/types/ByteSize.h"
#include "keymist/core/types/Version.h"

const auto version = keymist::core::types::Version::parse("1.4.0");
const auto fileSize =
    keymist::core::types::ByteSize::fromBytes(5 * 1024 * 1024);

if (version && fileSize.mebibytes() == 5.0)
{
    // Valid version and an exact five-mebibyte count.
}
```

## 13. Testing

Deterministic GoogleTest suites live in `tests/core/types/` and are registered
with the existing `keymist_core_tests` target. They cover:

- identifier type separation, invalid/default state, reconstruction, hashing,
  and generated uniqueness;
- rational normalization, sign handling, range rejection, comparison, and
  fractional frame rates;
- time conversion, negative values, saturation, comparison, and range
  boundaries;
- geometry defaults, empty states, half-open containment, and overlap;
- color defaults, clamping, and equality;
- version parsing, rejection, formatting, and comparison;
- byte-size storage, comparison, and display conversions.

The exact timebase system has additional deterministic suites in
`tests/core/time/`; see [Timebase system](TIMEBASE_SYSTEM.md).

The frame-rate and video-standards system has additional deterministic suites
in `tests/core/video/`; see
[Frame rate and video standards](FRAME_RATE_AND_VIDEO_STANDARDS.md).

The tests are headless and do not link Qt. Linux and CI verification are not
claimed by this document; see the build report for the exact environments that
were exercised.
