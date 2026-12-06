# Timebase system

## 1. Purpose

`keymist::core::time` provides exact, Qt-independent time representation and
explicit conversion for media, timeline, and audio code. It answers four
different questions without mixing them:

- **When is this?** A `Timestamp` is a signed tick count paired with the
  `Timebase` that gives each tick its duration.
- **How long is this?** A duration uses the same tick-and-timebase
  representation; a timestamp difference is an exact tick count in one shared
  timebase.
- **Which frame is this?** A frame index is a zero-based integer count of frame
  intervals at an exact `FrameRate`.
- **Which audio sample is this?** A sample index is an integer count of sample
  intervals at a `SampleRate`.

The system deliberately separates these concepts. A tick count without a
timebase is not a time. A frame index is not a timestamp. A sample rate is not a
sample index. Converting between them is always an explicit call with an explicit
rounding policy.

The implementation is part of the existing `keymist_core` static library. It adds
no new target, no Qt dependency, and no third-party dependency.

## 2. Headers

| Header | Contents |
| --- | --- |
| `keymist/core/time/Timebase.h` | `Timebase`, `Timestamp`. |
| `keymist/core/time/FrameRate.h` | `FrameRate` and exact frame durations. |
| `keymist/core/time/SampleRate.h` | `SampleRate` and exact sample durations. |
| `keymist/core/time/TimeConversion.h` | `RoundingPolicy`, timebase conversion, project-time bridges, frame and sample helpers, alignment, and frame ranges. |
| `keymist/core/time/TimeSystem.h` | Convenience header for the complete system. Prefer the specific header in production code. |

The implementation lives in `src/core/src/time/`. Tests live in
`tests/core/time/` and are part of the existing `keymist_core_tests` target.

## 3. Timebase and timestamp

### Timebase

`Timebase` stores the duration of one tick as an exact, positive
`keymist::core::types::Rational` number of seconds per tick. The default value is
`0/1` and is invalid.

| Factory | Seconds per tick | Meaning |
| --- | --- | --- |
| `Timebase::project()` | `1/240000` | Keymist project editing time. |
| `Timebase::milliseconds()` | `1/1000` | One tick per millisecond. |
| `Timebase::seconds()` | `1/1` | One tick per second. |
| `Timebase::fromTicksPerSecond(n)` | `1/n` | `n` ticks per second. |
| `Timebase::fromSecondsPerTick(r)` | `r` | Arbitrary positive rational duration. |

`Timebase::project()` matches the existing `types::TimeValue` tick rate exactly.
It is the bridge between generic media time and project editing time, not a
replacement for either.

A timebase is a unit, not an instant. `1/48000` means one tick is one 48 kHz
sample interval; it does not mean "sample 48000". Likewise `1001/30000` means one
tick is one frame interval at 30000/1001 FPS.

### Timestamp

`Timestamp` stores a signed `std::int64_t` tick count and a `Timebase`. The
default value has zero ticks and an invalid timebase; `fromTicks()` and `zero()`
validate the timebase and return `Result<Timestamp>`.

- Tick counts are signed so positions before an origin, relative offsets, and
  negative media timestamps are representable.
- Equality compares both the tick count and the timebase. The same tick count in
  two different timebases is not equal.
- `compare()` and `differenceInTicks()` reject timestamps with different
  timebases. Convert one value explicitly first.
- `offsetByTicks()` adds a signed tick offset in the same timebase and reports
  overflow instead of wrapping.
- There is no implicit conversion between timestamps with different timebases,
  and no implicit conversion to or from `double`.

## 4. Frame rate and sample rate

### FrameRate

`FrameRate` stores an exact positive rational number of frames per second. It is
not a decimal approximation, so 24000/1001, 30000/1001, and 60000/1001 remain
exact.

Common factories are `film23_976()`, `film24()`, `pal25()`, `ntsc29_97()`,
`rate30()`, `rate48()`, `pal50()`, `ntsc59_94()`, `rate60()`, `rate100()`,
`ntsc119_88()`, and `rate120()`. `fromFraction()` accepts any positive rational
rate and rejects zero, negative, or zero-denominator input.

The video standards system reuses this exact type rather than defining a second
frame-rate representation. See
[Frame rate and video standards](FRAME_RATE_AND_VIDEO_STANDARDS.md).

`frameDuration()` returns the exact duration of one frame as a `Timebase`. For
example, 30000/1001 FPS yields 1001/30000 seconds per frame. Frame indices are
zero-based: frame 0 begins at the origin, and the range for frame `n` is
`[n / rate, (n + 1) / rate)`.

### SampleRate

`SampleRate` stores a positive `std::int32_t` number of samples per second.
`fromHertz()` rejects zero and negative rates. Common factories are `hz44100()`,
`hz48000()`, `hz88200()`, and `hz96000()`; any other positive integer rate is
supported through `fromHertz()`.

`sampleDuration()` returns the exact duration of one sample interval as a
`Timebase` (`1/rate` seconds). Sample indices are integer counts, not fractional
positions.

## 5. Conversion model

All timebase conversion uses exact integer arithmetic:

```text
destinationTicks =
    sourceTicks * (sourceNumerator * destinationDenominator)
                / (sourceDenominator * destinationNumerator)
```

The implementation:

1. Validates both timebases.
2. Reduces the rational factor with `std::gcd`.
3. Cancels the tick magnitude against the denominator where possible.
4. Performs a 128-bit intermediate multiplication and division using portable
   high/low arithmetic, so no compiler-specific `__int128` extension is
   required.
5. Reports any result outside the signed 64-bit range as an error.

No floating-point value participates in authoritative time conversion.

### Rounding policies

| Policy | Behavior |
| --- | --- |
| `TowardZero` | Discard the fractional part and move toward zero. |
| `Floor` | Move toward negative infinity. |
| `Ceiling` | Move toward positive infinity. |
| `Nearest` | Choose the closest value. Exact half-way cases move away from zero. |
| `Exact` | Return an error if the result is not exactly representable. |

`Nearest` is deliberately defined as ties away from zero, so `+0.5` becomes `+1`
and `-0.5` becomes `-1`. Callers that need banker's rounding or another tie rule
must implement it outside this layer.

### Explicit conversions

- `convertTicks(ticks, source, destination, policy)` converts a raw tick count.
- `convert(timestamp, destination, policy)` returns a `Timestamp` carrying the
  destination timebase.
- `toProjectTime(timestamp, policy)` and `fromProjectTime(time, destination,
  policy)` bridge generic media time and the 240 kHz project timebase.

The project timebase represents common video rates and 48 kHz audio exactly. It
does not represent every rate exactly; 44.1 kHz audio, for example, needs an
explicit rounding policy when converted to project ticks.

## 6. Frames and samples

### Frames

- `frameIndexToTimestamp(index, rate)` produces a timestamp whose timebase is one
  frame.
- `frameIndexToProjectTime(index, rate, policy)` produces project editing time.
- `timestampToFrameIndex(timestamp, rate, policy)` and
  `projectTimeToFrameIndex(time, rate, policy)` produce integer frame indices.
- `isFrameAligned(timestamp, rate)` and
  `isProjectTimeFrameAligned(time, rate)` report whether a position lies exactly
  on a frame boundary.
- `frameRange(firstFrame, frameCount, rate)` returns a half-open
  `types::TimeRange` covering frames `[firstFrame, firstFrame + frameCount)`.
  Both boundaries must be exactly representable in project time, and the count
  must be non-negative.

Frame ranges follow the existing half-open convention. Adjacent ranges such as
`[0, 1)` and `[1, 2)` share no instants, and an empty range contains no frames.

### Samples

- `sampleIndexToTimestamp(index, rate)` produces a timestamp whose timebase is one
  sample.
- `sampleIndexToProjectTime(index, rate, policy)` produces project editing time.
- `timestampToSampleIndex(timestamp, rate, policy)` and
  `projectTimeToSampleIndex(time, rate, policy)` produce integer sample indices.

The helpers do not perform sample-rate conversion, resampling, or audio
processing. They only map between sample indices and time.

## 7. Error handling

Failures use the existing `keymist::core::errors` system with
`ErrorCode::InvalidArgument`, the `Core` category, and the module name
`core.time`. Errors are returned through `Result<T>` and never thrown for
ordinary invalid input.

Reported conditions include:

- an invalid or zero-duration timebase;
- a non-positive frame rate or sample rate;
- an unknown rounding policy;
- an `Exact` conversion that is not exactly representable;
- a result outside the signed 64-bit tick range;
- a negative frame count or a frame range whose end index overflows;
- a frame-range boundary that cannot be represented exactly in project time.

## 8. Design decisions

- **One time representation, not two.** `Timestamp` and `Timebase` are the generic
  representation; `types::TimeValue` remains the fixed 240 kHz project editing
  time. The bridge is explicit rather than duplicating a second timeline clock.
- **Rational units.** Timebases and frame rates are rational, so fractional NTSC
  rates do not accumulate floating-point error.
- **No implicit conversion.** Different timebases cannot be compared, subtracted,
  or assigned without an explicit conversion call.
- **Explicit rounding.** Every potentially inexact conversion names its policy.
  `Exact` is available when silent rounding is unacceptable.
- **Portable overflow detection.** The 128-bit intermediate arithmetic is
  implemented with standard 64-bit operations and works on MSVC, GCC, and Clang.
- **Reuse existing value types.** `Rational`, `TimeValue`, `TimeRange`, `Result`,
  and `Error` are reused rather than replaced.

## 9. Deferred scope

The following are intentionally outside the current system:

- timecode display and parsing, including drop-frame timecode;
- variable-frame-rate indexing and per-frame rate changes;
- video format, resolution, scan, preset, and capability metadata (see
  [Frame rate and video standards](FRAME_RATE_AND_VIDEO_STANDARDS.md));
- timeline data structures, playback engines, audio engines, and scheduling;
- FFmpeg or other media integration;
- serialization formats for timestamps, timebases, or frame rates;
- UI formatting and localization;
- rates whose normalized rational components do not fit in 32 bits;
- pull-down, cadence, and frame-rate conversion algorithms.

These features should build on this system rather than introduce another time
representation.

## 10. Usage examples

### Media timestamp to project time

```cpp
#include "keymist/core/time/TimeConversion.h"
#include "keymist/core/time/Timebase.h"

using namespace keymist::core::time;

const Timebase audioTimebase =
    Timebase::fromTicksPerSecond(48000).value();

const auto mediaTime = Timestamp::fromTicks(48000, audioTimebase);

if (mediaTime)
{
    const auto projectTime =
        toProjectTime(mediaTime.value(), RoundingPolicy::Exact);

    if (projectTime)
    {
        // One second at 48 kHz is exactly 240000 project ticks.
    }
}
```

### Frame index at an exact fractional rate

```cpp
#include "keymist/core/time/TimeConversion.h"

using namespace keymist::core::time;

const auto frame =
    frameIndexToProjectTime(1, FrameRate::ntsc29_97(), RoundingPolicy::Exact);

if (frame)
{
    // 8008 project ticks, exactly one 30000/1001 frame.
}
```

### Explicit rounding for 44.1 kHz audio

```cpp
const auto sample =
    sampleIndexToProjectTime(1, SampleRate::hz44100(), RoundingPolicy::Nearest);

if (sample)
{
    // 5 project ticks. The exact value is 800/147 ticks.
}
```

## 11. Testing

Deterministic GoogleTest suites in `tests/core/time/` cover:

- timebase validation, normalization, ordering, and the project/millisecond/
  second factories;
- timestamp construction, invalid defaults, timebase-sensitive equality,
  same-timebase comparison, tick offsets, differences, and overflow;
- exact and fractional frame rates, common rates, frame durations, and ordering;
- sample-rate validation, common rates, sample durations, and ordering;
- exact and rounded conversion in both directions, positive and negative
  values, half-away-from-zero ties, `Exact` failures, and overflow;
- project-time bridges, zero-based frame and sample indices, frame alignment,
  and half-open frame ranges;
- invalid timebases, rates, policies, and non-representable frame boundaries.

The suites use no clock, network, sleeps, or timing assumptions.

## 12. Verification

The system is built and tested locally with MSVC 19.44 on Windows in Debug and
Release. Linux/GCC/Clang and CI verification are not claimed by this document;
see the build report for the environments that were actually exercised.
