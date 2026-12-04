#include "keymist/core/types/Ids.h"

#include <atomic>
#include <random>

namespace keymist::core::types::detail
{

namespace
{

// A random starting point makes collisions between separate processes unlikely
// without making uniqueness depend on wall-clock time. The counter still
// guarantees that a single process never repeats a value until it wraps.
std::uint64_t initialIdSeed() noexcept
{
    try
    {
        std::random_device device;
        const std::uint64_t high =
            static_cast<std::uint64_t>(device()) << 32U;
        const std::uint64_t low = static_cast<std::uint64_t>(device());
        const std::uint64_t seed = high ^ low;
        return seed == 0 ? 1 : seed;
    }
    catch (...)
    {
        // Some platforms cannot provide entropy. The counter remains
        // process-unique; only cross-process collision resistance is reduced.
        return 0x9E3779B97F4A7C15ULL;
    }
}

} // namespace

std::uint64_t nextIdValue() noexcept
{
    static std::atomic<std::uint64_t> counter{initialIdSeed()};

    std::uint64_t value = counter.fetch_add(1, std::memory_order_relaxed);

    // Zero is reserved for the invalid identifier. Wrapping past 2^64-1 is not
    // reachable in practice, but skipping zero keeps the invariant intact.
    if (value == 0)
    {
        value = counter.fetch_add(1, std::memory_order_relaxed);

        if (value == 0)
        {
            value = 1;
        }
    }

    return value;
}

} // namespace keymist::core::types::detail
