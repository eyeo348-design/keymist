# UUID system

## 1. Purpose and scope

`keymist::core::uuid` provides the persistent object-identity foundation for
Keymist. It implements a 16-byte UUID value type, strict canonical parsing and
formatting, UUIDv7 and UUIDv4 generation, secure random acquisition, and the
strongly typed identifiers used by the rest of Core.

The layer is Qt-independent and uses only the C++20 standard library and the
existing Keymist error types. It does not implement project serialization,
timeline behavior, undo/redo, media relinking, or import logic. Those features
consume the identifiers this layer provides.

## 2. Architecture

| Component | Header | Responsibility |
| --- | --- | --- |
| `Uuid` | `keymist/core/uuid/Uuid.h` | 128-bit value, byte access, parsing, formatting, comparison, hashing. |
| `UuidGenerator` | `keymist/core/uuid/UuidGenerator.h` | RFC 9562 UUIDv7 and UUIDv4 generation with injectable clock and random sources. |
| `generateV7()`, `generateV4()` | `keymist/core/uuid/UuidGenerator.h` | Process-wide convenience functions backed by one thread-safe generator. |
| `StrongId<Tag>` | `keymist/core/types/Ids.h` | Type-safe identifier wrapping one `Uuid`. |

The platform CSPRNG is hidden behind `detail::fillSecureRandom()` in
`src/core/src/uuid/SecureRandom.h`. The public headers contain no operating
system headers and no platform types. `SecureRandomWindows.cpp` and
`SecureRandomPosix.cpp` are selected by CMake; no separate target is created.

Dependency direction:

```
core::types::StrongId  ->  core::uuid::Uuid
core::uuid::UuidGenerator  ->  core::uuid::Uuid
core::uuid::UuidGenerator  ->  core::errors::Result / Error
core::uuid::UuidGenerator  ->  platform CSPRNG (private implementation)
```

## 3. RFC 9562 compliance

The implementation follows the RFC 9562 layouts for the two generated versions:

### UUIDv4

| Field | Bits | Source |
| --- | --- | --- |
| `random_a` | 48 | Secure random |
| `version` | 4 | `0100` (4) |
| `random_b` | 12 | Secure random |
| `variant` | 2 | `10` |
| `random_c` | 62 | Secure random |

All 122 non-version, non-variant bits come directly from the platform CSPRNG.
No timestamp, process identifier, thread identifier, memory address, or
user-space PRNG is used.

### UUIDv7

| Field | Bits | Source |
| --- | --- | --- |
| `unix_ts_ms` | 48 | System clock in Unix milliseconds |
| `ver` | 4 | `0111` (7) |
| `rand_a` | 12 | Monotonic counter seeded from secure random data |
| `var` | 2 | `10` |
| `rand_b` | 62 | Secure random data |

The timestamp uses Unix epoch milliseconds and is encoded big-endian. The
version and variant bits are set exactly as specified.

### What is implemented

- The RFC 9562 UUIDv4 and UUIDv7 bit layouts.
- Nil UUID representation and detection.
- RFC variant detection (the `10` prefix in byte 8).
- Version extraction, including versions other than 4 and 7.
- Canonical parsing and formatting that preserve every one of the 128 bits.
- 16-byte network-order exchange.

### What is not claimed

- UUIDv1, v2, v3, v5, v6, v8, and non-standard UUIDs are not generated.
  Parsed values with any version or variant are preserved unchanged.
- Name-based (MD5/SHA-1) UUID generation is not implemented.
- The implementation does not claim conformance for every optional RFC 9562
  feature, nor does it claim that arbitrary external UUIDs are semantically
  meaningful. It implements the mandatory representation and the v4/v7
  generation rules relevant to Keymist.
- Parsing does not reject unknown versions. Version validation is a separate
  caller decision through `Uuid::version()` and `Uuid::hasRfcVariant()`.

## 4. UUIDv7 and UUIDv4

UUIDv7 is the default because its leading timestamp keeps identifiers created
close together in time close together when sorted, which improves database and
container locality and makes chronological diagnostics possible. It remains
random enough for stable identity and does not embed a MAC address.

UUIDv4 is available as an explicit alternative for callers that must not expose
an approximate creation time or that need an unsequenced value. Generation is
always explicit; a UUID's version is never changed and an existing identifier is
never regenerated during loading, copying, or undo/redo.

`Uuid::timestampMilliseconds()` returns the raw 48-bit field. It is meaningful
only for UUIDv7 values; callers must check `version()` before interpreting it.
The timestamp records when the UUID was generated, not necessarily when the
application object was created or modified.

## 5. Internal byte representation

A UUID is stored as `std::array<std::uint8_t, 16>` in RFC network order:

| Byte index | UUID field |
| --- | --- |
| `0`-`3` | `time_high` / first 32 bits |
| `4`-`5` | `time_mid` |
| `6` | version and high 4 bits of the next field |
| `7` | remaining 8 bits of `rand_a` |
| `8` | variant and high 6 bits of `rand_b` |
| `9`-`15` | remaining 56 bits of `rand_b` |

Byte 0 holds the most significant byte of the first field. There is no union,
packed struct, bit-field struct, or native-endian integer reinterpretation.
Copying and comparison use the byte array directly, so behavior is identical on
little-endian and big-endian machines.

Equality compares all 16 bytes. Ordering is lexicographic byte order, which is
also the numeric order of the 128-bit value when written most-significant-byte
first. For UUIDv7 values from one generator, this is generation order.

## 6. Canonical string format

Output is always the lowercase canonical form:

```
xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx
```

- Exactly 36 characters.
- Hyphens at indexes 8, 13, 18, and 23.
- 32 hexadecimal digits; output uses `0-9a-f`.

Parsing accepts the same layout with either uppercase or lowercase hexadecimal
digits. It rejects braces, URN prefixes, whitespace, missing or misplaced
hyphens, non-hex characters, and every other length. A successful parse
preserves the exact 128-bit value.

The textual form is for display, logs, and external interfaces. UUIDs are not
stored internally as strings.

## 7. Secure random sources

| Platform | Source | Handling |
| --- | --- | --- |
| Windows | `BCryptGenRandom` with `BCRYPT_USE_SYSTEM_PREFERRED_RNG` | `bcrypt.lib` is linked privately. Negative `NTSTATUS` becomes an error. |
| Linux | `getrandom()` | Retries `EINTR`, handles partial reads, and falls back to `/dev/urandom` only when `getrandom` reports `ENOSYS`. |
| Other POSIX | `/dev/urandom` | Retries `EINTR`, handles partial reads, and reports open/read failures. |

There is no fallback to `std::random_device`, `std::rand`, time, process
identifiers, or any other predictable source. If secure bytes cannot be
obtained, generation fails with `ErrorCode::ResourceUnavailable`. The caller
must handle that failure; no Nil or guessed UUID is returned.

On Linux, `/dev/urandom` is the kernel CSPRNG and is used only when the
`getrandom` syscall is unavailable. The fallback is not a weak source.

## 8. Thread safety and monotonic generation

`StrongId::generate()` and the `generateV7()`/`generateV4()` convenience
functions use one process-wide `UuidGenerator`. Its construction is
thread-safe under the C++20 function-local static rules.

`UuidGenerator::generateV7()` acquires random bytes and the timestamp before
taking its mutex, then holds the mutex only while updating the timestamp and
12-bit counter. `generateV4()` has no shared mutable state and does not lock.
Injected timestamp and random callables must themselves be thread-safe when the
same generator is shared.

Monotonic algorithm:

1. Read the current Unix time in milliseconds. Reject values outside
   `0` to `2^48 - 1`.
2. Obtain 10 secure random bytes: 8 for `rand_b` and 2 to seed the 12-bit
   counter.
3. Under the mutex:
   - On the first call, record the timestamp and use the random counter seed.
   - When time advances, record the new timestamp and use a fresh random seed.
   - When time is unchanged **or the clock moves backwards**, keep the last
     issued timestamp and increment the counter. The clock is never allowed to
     move an identifier backwards.
   - When the 12-bit counter is exhausted, advance the stored timestamp by one
     millisecond and reseed the counter. This may place the timestamp slightly
     ahead of wall-clock time.
   - At the maximum 48-bit timestamp with an exhausted counter, generation
     fails instead of wrapping.
4. Encode the timestamp, counter, version, variant, and random bits.

Guarantees:

- One `UuidGenerator` never emits the same UUID twice before the 48-bit
  timestamp range is exhausted, including across threads.
- UUIDv7 values from one generator are non-decreasing in byte order and
  strictly increase for distinct calls.
- Up to 4096 identifiers can be produced per stored millisecond before the
  generator borrows the next millisecond.
- Separate `UuidGenerator` instances and separate processes do not share the
  counter. Their uniqueness relies on the 62 random `rand_b` bits plus the
  12-bit seeded counter and timestamp, so collisions are possible only with
  negligible probability, not by construction.

The default generator uses the system clock, so even monotonic output follows
wall-clock changes forward. A clock jump far into the future is accepted if it
fits the 48-bit field; a later rollback keeps that higher timestamp.

## 9. Strongly typed identifiers

`keymist::core::types` defines:

- `ProjectId`
- `MediaId`
- `TrackId`
- `ClipId`
- `EffectId`
- `KeyframeId`
- `SequenceId`

Each is a distinct `StrongId<Tag>` type wrapping one `Uuid`.

Rules:

- Default construction produces the Nil UUID, which is the invalid state.
- `fromUuid()` rejects Nil with `ErrorCode::InvalidArgument`; any other UUID,
  including an unknown version or non-RFC variant, is preserved so that
  existing project data is never silently altered.
- `generate()` uses the central UUIDv7 generator and returns an error if secure
  randomness or the clock fails.
- `uuid()` exposes the underlying UUID for serialization. `bytes()` provides the
  exact 16 bytes; `toString()` provides the canonical text.
- Copying, moving, and deserializing don't generate new values.
- Equality, ordering, and `std::hash` work without losing type safety.

There is intentionally no implicit conversion between identifier types or
between an identifier and a UUID. Callers use `fromUuid()` explicitly.

## 10. Error handling

The UUID layer uses the existing `keymist::core::errors` types. Errors carry
`ErrorCategory::Core` and the module name `core.uuid` (or `core.types` for
identifier construction).

| Condition | Code | Result |
| --- | --- | --- |
| Malformed text, wrong length, invalid hex | `InvalidArgument` | `Uuid::parse()` |
| Nil UUID passed to an identifier factory | `InvalidArgument` | `StrongId::fromUuid()` |
| Timestamp outside the 48-bit range | `InvalidArgument` | `UuidGenerator::generateV7()` |
| Counter exhausted at maximum timestamp | `InvalidArgument` | `UuidGenerator::generateV7()` |
| CSPRNG unavailable or failed | `ResourceUnavailable` | generation |
| Missing injected generator source | `InternalFailure` | generation |

Constructing or propagating an `Error` never logs. Callers report the failure
once at the layer that handles it.

## 11. Hashing and containers

`std::hash<Uuid>` mixes all 16 bytes with a fixed 64-bit FNV-1a-style
algorithm. Equal UUIDs always produce equal hashes within one process and
implementation. Strong identifiers forward to the UUID hash.

Hash values are not identifiers, are not persistent, and are not guaranteed
stable across application versions, standard-library implementations, build
configurations, or platforms. Do not store them in project files or use them as
UUIDs.

`Uuid` and every `StrongId` type work with `std::unordered_map` and
`std::unordered_set`.

## 12. Performance considerations

- `Uuid` is exactly 16 bytes, trivially copyable, and has no heap allocation.
- Parsing and formatting return/allocate a string; keep them out of per-frame
  or per-sample paths.
- UUIDv7 generation takes one short mutex for its state update. Random and clock
  calls happen outside the lock.
- UUIDv4 generation does not lock the generator.
- Strong identifiers store the UUID inline and add no allocation.
- No background threads, pools, or global registries are introduced.

No benchmark framework was added. Correctness and predictable behavior take
priority over micro-optimization.

## 13. Project persistence considerations

The UUID layer supports, but does not implement, these policies:

### Reopening a project

Store the canonical text or the exact 16 bytes. Parse and call `fromUuid()`;
never call `generate()` while loading. IDs then remain unchanged across saves
and application versions.

### Duplicating a project

A duplicated project should receive a new `ProjectId`. Child identifiers are a
policy decision: preserving them is safe only if the copy stays in a separate
project namespace and references are remapped consistently. If child objects
from different projects can ever meet, assign new IDs and build an explicit
old-to-new map so internal references are rewritten. Do not regenerate children
silently.

### Media relinking

`MediaId` identifies the asset, not its path. A moved or renamed file keeps its
identifier after a successful relink. Paths belong in media metadata, never in
the identity.

### Timeline editing

Moving, trimming, reordering, or reassigning a clip changes its placement, not
its `ClipId`. Keys such as `KeyframeId` remain stable across edits.

### Undo and redo

Undo/redo stores and restores existing UUIDs. Removing an object from a
container and restoring it later does not justify a new ID.

### Import

Imported objects need deterministic collision handling. A future importer
should compare incoming UUIDs with the destination set and either reject,
remap, or namespace them. Silent overwrite is not acceptable. This task only
provides the value and container support needed for that policy.

## 14. Privacy and security limitations

- UUIDs are identifiers, not secrets, capabilities, authentication tokens, or
  access-control mechanisms.
- UUIDv4 and UUIDv7 do not embed MAC addresses, hostnames, or machine
  identifiers.
- UUIDv7 exposes an approximate generation timestamp in its first 48 bits.
  Applications that must not reveal creation time should use UUIDv4.
- The 12-bit counter is seeded from secure random data, but its value is visible
  and is not a secret.
- Knowing a UUID must never be sufficient to authorize access to an object.
- The generator does not expose its internal state. The public API cannot query
  the counter or retrieve future values.

## 15. Known limitations and future improvements

- No UUIDv1/v3/v5/v6/v8 generation; only v4 and v7 are required today.
- No distributed coordination. Cross-process uniqueness relies on randomness,
  not a shared node identifier.
- No project serialization or schema. The canonical string and byte forms are
  provided, but no file format is defined here.
- Injected generator sources are test seams, not a pluggable production policy.
- Other POSIX platforms use `/dev/urandom`; only Windows and Linux are current
  supported targets and only Windows was exercised in the preparation
  environment.
- If future features need stronger cross-process guarantees, a node identifier
  or a UUIDv7 custom layout would require an explicit design decision and
  migration story.

## 16. Usage examples

### Generating and formatting

```cpp
#include "keymist/core/uuid/UuidGenerator.h"

const auto generated = keymist::core::uuid::generateV7();

if (generated)
{
    const std::string text = generated.value().toString();
    const auto &bytes = generated.value().bytes();
}
```

### Parsing external text

```cpp
#include "keymist/core/uuid/Uuid.h"

const auto parsed =
    keymist::core::uuid::Uuid::parse("01890c2a-7b3c-7def-8abc-0123456789ab");

if (parsed && parsed.value().version() == 7)
{
    const auto timestamp = parsed.value().timestampMilliseconds();
}
```

### Strong identifiers

```cpp
#include "keymist/core/types/Ids.h"

using keymist::core::types::ClipId;

const auto created = ClipId::generate();

if (created)
{
    const keymist::core::uuid::Uuid &uuid = created.value().uuid();
}

const auto restored = ClipId::fromUuid(parsed.value());

if (restored)
{
    // Existing identity, preserved exactly.
}
```

### UUIDv4 for privacy-sensitive callers

```cpp
#include "keymist/core/uuid/UuidGenerator.h"

const auto privateId = keymist::core::uuid::generateV4();
```
