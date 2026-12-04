#include "keymist/core/uuid/UuidGenerator.h"

#include "SecureRandom.h"

#include "keymist/core/errors/Error.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>

namespace keymist::core::uuid
{

namespace
{

constexpr std::uint64_t kMaxTimestampMilliseconds = 0xFFFFFFFFFFFFULL;
constexpr std::uint16_t kMaxCounter = 0x0FFFU;

core::errors::Result<Uuid> generatorFailure(core::errors::ErrorCode code,
                                            std::string message,
                                            std::string detail)
{
    return core::errors::Result<Uuid>::failure(
        core::errors::makeError(code, core::errors::ErrorCategory::Core,
                                std::move(message))
            .withModule("core.uuid")
            .withDetail(std::move(detail)));
}

core::errors::Result<std::int64_t> systemTimestampMilliseconds()
{
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(now).count();

    return core::errors::Result<std::int64_t>::success(
        static_cast<std::int64_t>(milliseconds));
}

UuidGenerator &defaultGenerator()
{
    static UuidGenerator generator;
    return generator;
}

} // namespace

UuidGenerator::UuidGenerator()
    : UuidGenerator(
          []() { return systemTimestampMilliseconds(); },
          [](std::span<std::uint8_t> buffer)
          { return detail::fillSecureRandom(buffer); })
{
}

UuidGenerator::UuidGenerator(TimestampSource timestampSource,
                             RandomSource randomSource)
    : timestampSource_(std::move(timestampSource)),
      randomSource_(std::move(randomSource))
{
}

core::errors::Result<std::uint64_t> UuidGenerator::currentTimestampMilliseconds()
{
    if (!timestampSource_)
    {
        return core::errors::Result<std::uint64_t>::failure(
            core::errors::makeError(core::errors::ErrorCode::InternalFailure,
                                    core::errors::ErrorCategory::Core,
                                    "UUID generator has no timestamp source")
                .withModule("core.uuid"));
    }

    const auto now = timestampSource_();

    if (!now)
    {
        return core::errors::Result<std::uint64_t>::failure(now.error());
    }

    if (now.value() < 0 ||
        static_cast<std::uint64_t>(now.value()) > kMaxTimestampMilliseconds)
    {
        return core::errors::Result<std::uint64_t>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::InvalidArgument,
                core::errors::ErrorCategory::Core,
                "Timestamp is outside the UUIDv7 48-bit millisecond range")
                .withModule("core.uuid")
                .withDetail(std::to_string(now.value())));
    }

    return core::errors::Result<std::uint64_t>::success(
        static_cast<std::uint64_t>(now.value()));
}

core::errors::Result<void>
UuidGenerator::fillRandom(std::span<std::uint8_t> buffer)
{
    if (!randomSource_)
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(core::errors::ErrorCode::InternalFailure,
                                    core::errors::ErrorCategory::Core,
                                    "UUID generator has no random source")
                .withModule("core.uuid"));
    }

    return randomSource_(buffer);
}

core::errors::Result<Uuid> UuidGenerator::generateV7()
{
    const auto nowResult = currentTimestampMilliseconds();

    if (!nowResult)
    {
        return core::errors::Result<Uuid>::failure(nowResult.error());
    }

    const std::uint64_t now = nowResult.value();

    // 8 random bytes for rand_b plus 2 bytes used to seed the 12-bit counter.
    // Randomness is acquired before the state lock so the lock covers only the
    // counter update.
    std::array<std::uint8_t, 10> random{};
    const auto filled = fillRandom(random);

    if (!filled)
    {
        return core::errors::Result<Uuid>::failure(filled.error());
    }

    const std::uint16_t seed = static_cast<std::uint16_t>(
        ((static_cast<std::uint16_t>(random[8]) << 8U) |
         static_cast<std::uint16_t>(random[9])) &
        kMaxCounter);

    std::uint64_t timestamp = 0;
    std::uint16_t counter = 0;

    {
        const std::lock_guard<std::mutex> lock(mutex_);

        if (!state_.initialized)
        {
            state_.initialized = true;
            state_.lastTimestampMilliseconds = now;
            state_.counter = seed;
        }
        else if (now > state_.lastTimestampMilliseconds)
        {
            state_.lastTimestampMilliseconds = now;
            state_.counter = seed;
        }
        else if (state_.counter < kMaxCounter)
        {
            // Same millisecond, or the clock moved backwards: keep the last
            // timestamp and advance the counter.
            ++state_.counter;
        }
        else
        {
            if (state_.lastTimestampMilliseconds == kMaxTimestampMilliseconds)
            {
                return generatorFailure(
                    core::errors::ErrorCode::InvalidArgument,
                    "UUIDv7 timestamp range is exhausted",
                    "the monotonic counter overflowed at the maximum "
                    "48-bit millisecond value");
            }

            // Borrow the next millisecond. The counter is reseeded so that a
            // later call at real-time wall clock cannot repeat this value.
            ++state_.lastTimestampMilliseconds;
            state_.counter = seed;
        }

        timestamp = state_.lastTimestampMilliseconds;
        counter = state_.counter;
    }

    Uuid::Bytes bytes{};

    bytes[0] = static_cast<std::uint8_t>((timestamp >> 40U) & 0xFFU);
    bytes[1] = static_cast<std::uint8_t>((timestamp >> 32U) & 0xFFU);
    bytes[2] = static_cast<std::uint8_t>((timestamp >> 24U) & 0xFFU);
    bytes[3] = static_cast<std::uint8_t>((timestamp >> 16U) & 0xFFU);
    bytes[4] = static_cast<std::uint8_t>((timestamp >> 8U) & 0xFFU);
    bytes[5] = static_cast<std::uint8_t>(timestamp & 0xFFU);

    // Version 7 and a 12-bit monotonic counter in rand_a.
    bytes[6] = static_cast<std::uint8_t>(
        0x70U | ((static_cast<std::uint16_t>(counter) >> 8U) & 0x0FU));
    bytes[7] = static_cast<std::uint8_t>(counter & 0xFFU);

    // RFC variant in the two most significant bits of byte 8; the remaining
    // 62 bits come from secure random data.
    bytes[8] = static_cast<std::uint8_t>(0x80U | (random[0] & 0x3FU));

    for (std::size_t index = 0; index < 7; ++index)
    {
        bytes[9 + index] = random[1 + index];
    }

    return core::errors::Result<Uuid>::success(Uuid::fromBytes(bytes));
}

core::errors::Result<Uuid> UuidGenerator::generateV4()
{
    Uuid::Bytes bytes{};
    const auto filled = fillRandom(bytes);

    if (!filled)
    {
        return core::errors::Result<Uuid>::failure(filled.error());
    }

    bytes[6] = static_cast<std::uint8_t>((bytes[6] & 0x0FU) | 0x40U);
    bytes[8] = static_cast<std::uint8_t>((bytes[8] & 0x3FU) | 0x80U);

    return core::errors::Result<Uuid>::success(Uuid::fromBytes(bytes));
}

core::errors::Result<Uuid> generateV7()
{
    return defaultGenerator().generateV7();
}

core::errors::Result<Uuid> generateV4()
{
    return defaultGenerator().generateV4();
}

} // namespace keymist::core::uuid
