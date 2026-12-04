#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/uuid/Uuid.h"

#include <cstdint>
#include <functional>
#include <mutex>
#include <span>

namespace keymist::core::uuid
{

// Supplies the current Unix time in milliseconds. Returning an error stops the
// generation attempt; a value outside the 48-bit UUIDv7 range is rejected by
// the generator.
using TimestampSource = std::function<core::errors::Result<std::int64_t>()>;

// Fills the whole buffer with cryptographically secure random bytes. Returning
// an error stops the generation attempt. The production implementation uses
// the platform CSPRNG; tests inject deterministic sources.
using RandomSource =
    std::function<core::errors::Result<void>(std::span<std::uint8_t>)>;

// Generates RFC 9562 UUIDv4 and UUIDv7 values.
//
// The default constructor uses the system clock and the platform CSPRNG. The
// two-argument constructor injects deterministic sources for tests. Injected
// source callables must be safe to call from multiple threads when the
// generator is shared, because random and timestamp calls happen outside the
// generator's state lock.
//
// generateV7() serializes its state update with a mutex so timestamps and the
// monotonic counter never repeat across threads. generateV4() has no shared
// state and does not lock.
class UuidGenerator final
{
public:
    UuidGenerator();
    UuidGenerator(TimestampSource timestampSource, RandomSource randomSource);
    ~UuidGenerator() = default;

    UuidGenerator(const UuidGenerator &) = delete;
    UuidGenerator &operator=(const UuidGenerator &) = delete;
    UuidGenerator(UuidGenerator &&) = delete;
    UuidGenerator &operator=(UuidGenerator &&) = delete;

    // Generates a UUIDv7 with the current timestamp and secure random data.
    //
    // Within one millisecond, a 12-bit counter in rand_a increases by one per
    // call, so values from this generator are unique and lexicographically
    // increasing. When the counter is exhausted, the timestamp advances by one
    // millisecond and the counter is reseeded; the resulting timestamp may be
    // slightly ahead of wall-clock time. If the clock moves backwards, the last
    // issued timestamp is retained instead of going back.
    [[nodiscard]] core::errors::Result<Uuid> generateV7();

    // Generates a UUIDv4 from secure random bytes only. It does not use the
    // clock, process identifiers, or the monotonic state.
    [[nodiscard]] core::errors::Result<Uuid> generateV4();

private:
    struct State
    {
        bool initialized = false;
        std::uint64_t lastTimestampMilliseconds = 0;
        std::uint16_t counter = 0;
    };

    [[nodiscard]] core::errors::Result<std::uint64_t>
    currentTimestampMilliseconds();

    [[nodiscard]] core::errors::Result<void>
    fillRandom(std::span<std::uint8_t> buffer);

    TimestampSource timestampSource_;
    RandomSource randomSource_;
    std::mutex mutex_;
    State state_;
};

// Process-wide default generator, used by the convenience functions and by
// strongly typed identifiers. It is created on first use and is thread-safe.
[[nodiscard]] core::errors::Result<Uuid> generateV7();
[[nodiscard]] core::errors::Result<Uuid> generateV4();

} // namespace keymist::core::uuid
