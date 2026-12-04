#include "keymist/core/uuid/UuidGenerator.h"

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::errors::Result;
using keymist::core::errors::makeError;
using keymist::core::uuid::RandomSource;
using keymist::core::uuid::TimestampSource;
using keymist::core::uuid::Uuid;
using keymist::core::uuid::UuidGenerator;

TimestampSource clockFrom(std::shared_ptr<std::int64_t> now)
{
    return [now]() { return Result<std::int64_t>::success(*now); };
}

RandomSource fixedRandom(std::vector<std::uint8_t> values)
{
    auto data = std::make_shared<std::vector<std::uint8_t>>(std::move(values));

    return [data](std::span<std::uint8_t> buffer)
    {
        for (std::size_t index = 0; index < buffer.size(); ++index)
        {
            buffer[index] = (*data)[index % data->size()];
        }

        return Result<void>::success();
    };
}

RandomSource sequentialRandom()
{
    auto state = std::make_shared<std::uint8_t>(0);

    return [state](std::span<std::uint8_t> buffer)
    {
        for (std::uint8_t &byte : buffer)
        {
            byte = (*state)++;
        }

        return Result<void>::success();
    };
}

RandomSource failingRandom()
{
    return [](std::span<std::uint8_t>)
    {
        return Result<void>::failure(
            makeError(ErrorCode::ResourceUnavailable, "test random failure")
                .withModule("core.uuid"));
    };
}

TEST(UuidGeneratorTests, GeneratesVersionSevenWithRfcVariant)
{
    auto now = std::make_shared<std::int64_t>(1000);
    UuidGenerator generator(clockFrom(now), fixedRandom(std::vector<std::uint8_t>(10, 0)));

    const auto generated = generator.generateV7();

    ASSERT_TRUE(generated);
    EXPECT_EQ(generated.value().version(), 7U);
    EXPECT_TRUE(generated.value().hasRfcVariant());
    EXPECT_EQ(generated.value().timestampMilliseconds(), 1000U);
}

TEST(UuidGeneratorTests, EncodesTimestampAndRandomFields)
{
    auto now = std::make_shared<std::int64_t>(0);
    UuidGenerator generator(
        clockFrom(now), fixedRandom({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));

    const auto generated = generator.generateV7();

    ASSERT_TRUE(generated);

    // Timestamp 0, counter seed 0x0809, rand_b begins with random[0] = 0x00.
    const Uuid::Bytes &bytes = generated.value().bytes();
    EXPECT_EQ(bytes[0], 0x00);
    EXPECT_EQ(bytes[1], 0x00);
    EXPECT_EQ(bytes[2], 0x00);
    EXPECT_EQ(bytes[3], 0x00);
    EXPECT_EQ(bytes[4], 0x00);
    EXPECT_EQ(bytes[5], 0x00);
    EXPECT_EQ(bytes[6], 0x78);
    EXPECT_EQ(bytes[7], 0x09);
    EXPECT_EQ(bytes[8], 0x80);
    EXPECT_EQ(bytes[9], 0x01);
    EXPECT_EQ(bytes[10], 0x02);
    EXPECT_EQ(bytes[11], 0x03);
    EXPECT_EQ(bytes[12], 0x04);
    EXPECT_EQ(bytes[13], 0x05);
    EXPECT_EQ(bytes[14], 0x06);
    EXPECT_EQ(bytes[15], 0x07);
}

TEST(UuidGeneratorTests, EncodesKnownTimestampInNetworkOrder)
{
    auto now = std::make_shared<std::int64_t>(0x0123456789AB);
    UuidGenerator generator(clockFrom(now), fixedRandom(std::vector<std::uint8_t>(10, 0)));

    const auto generated = generator.generateV7();

    ASSERT_TRUE(generated);

    const Uuid::Bytes &bytes = generated.value().bytes();
    EXPECT_EQ(bytes[0], 0x01);
    EXPECT_EQ(bytes[1], 0x23);
    EXPECT_EQ(bytes[2], 0x45);
    EXPECT_EQ(bytes[3], 0x67);
    EXPECT_EQ(bytes[4], 0x89);
    EXPECT_EQ(bytes[5], 0xAB);
    EXPECT_EQ(generated.value().timestampMilliseconds(), 0x0123456789ABULL);
}

TEST(UuidGeneratorTests, IncrementsCounterWithinSameMillisecond)
{
    auto now = std::make_shared<std::int64_t>(1000);
    UuidGenerator generator(clockFrom(now), fixedRandom(std::vector<std::uint8_t>(10, 0)));

    const auto first = generator.generateV7();
    const auto second = generator.generateV7();
    const auto third = generator.generateV7();

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(third);

    EXPECT_EQ(first.value().timestampMilliseconds(), 1000U);
    EXPECT_EQ(second.value().timestampMilliseconds(), 1000U);
    EXPECT_EQ(third.value().timestampMilliseconds(), 1000U);

    EXPECT_EQ(first.value().bytes()[6], 0x70);
    EXPECT_EQ(second.value().bytes()[6], 0x70);
    EXPECT_EQ(third.value().bytes()[6], 0x70);
    EXPECT_EQ(first.value().bytes()[7], 0x00);
    EXPECT_EQ(second.value().bytes()[7], 0x01);
    EXPECT_EQ(third.value().bytes()[7], 0x02);

    EXPECT_LT(first.value(), second.value());
    EXPECT_LT(second.value(), third.value());
}

TEST(UuidGeneratorTests, KeepsLastTimestampWhenClockMovesBackwards)
{
    auto now = std::make_shared<std::int64_t>(5000);
    UuidGenerator generator(clockFrom(now), fixedRandom(std::vector<std::uint8_t>(10, 0)));

    const auto first = generator.generateV7();
    *now = 4000;
    const auto second = generator.generateV7();

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    EXPECT_EQ(first.value().timestampMilliseconds(), 5000U);
    EXPECT_EQ(second.value().timestampMilliseconds(), 5000U);
    EXPECT_EQ(second.value().bytes()[7], 0x01);
    EXPECT_LT(first.value(), second.value());
}

TEST(UuidGeneratorTests, BorrowsNextMillisecondWhenCounterOverflows)
{
    auto now = std::make_shared<std::int64_t>(1000);
    UuidGenerator generator(
        clockFrom(now),
        fixedRandom({0, 0, 0, 0, 0, 0, 0, 0, 0x0F, 0xFF}));

    const auto first = generator.generateV7();
    const auto second = generator.generateV7();
    const auto third = generator.generateV7();

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(third);

    EXPECT_EQ(first.value().timestampMilliseconds(), 1000U);
    EXPECT_EQ(first.value().bytes()[7], 0xFF);
    EXPECT_EQ(second.value().timestampMilliseconds(), 1001U);
    EXPECT_EQ(third.value().timestampMilliseconds(), 1002U);
    EXPECT_LT(first.value(), second.value());
    EXPECT_LT(second.value(), third.value());
}

TEST(UuidGeneratorTests, RejectsTimestampsOutsideThe48BitRange)
{
    auto now = std::make_shared<std::int64_t>(-1);
    UuidGenerator generator(clockFrom(now), fixedRandom(std::vector<std::uint8_t>(10, 0)));

    const auto negative = generator.generateV7();
    ASSERT_FALSE(negative);
    EXPECT_EQ(negative.error().code(), ErrorCode::InvalidArgument);

    *now = std::int64_t{1} << 48;
    const auto tooLarge = generator.generateV7();
    ASSERT_FALSE(tooLarge);
    EXPECT_EQ(tooLarge.error().code(), ErrorCode::InvalidArgument);
}

TEST(UuidGeneratorTests, RejectsCounterOverflowAtMaximumTimestamp)
{
    auto now = std::make_shared<std::int64_t>(0xFFFFFFFFFFFFLL);
    UuidGenerator generator(
        clockFrom(now),
        fixedRandom({0, 0, 0, 0, 0, 0, 0, 0, 0x0F, 0xFF}));

    const auto first = generator.generateV7();
    ASSERT_TRUE(first);
    EXPECT_EQ(first.value().timestampMilliseconds(), 0xFFFFFFFFFFFFULL);

    const auto exhausted = generator.generateV7();
    ASSERT_FALSE(exhausted);
    EXPECT_EQ(exhausted.error().code(), ErrorCode::InvalidArgument);
}

TEST(UuidGeneratorTests, ReportsRandomSourceFailure)
{
    auto now = std::make_shared<std::int64_t>(1000);
    UuidGenerator generator(clockFrom(now), failingRandom());

    const auto version7 = generator.generateV7();
    const auto version4 = generator.generateV4();

    ASSERT_FALSE(version7);
    EXPECT_EQ(version7.error().code(), ErrorCode::ResourceUnavailable);

    ASSERT_FALSE(version4);
    EXPECT_EQ(version4.error().code(), ErrorCode::ResourceUnavailable);
}

TEST(UuidGeneratorTests, PropagatesTimestampSourceFailure)
{
    const TimestampSource failingClock = []()
    {
        return Result<std::int64_t>::failure(
            makeError(ErrorCode::ResourceUnavailable, "test clock failure")
                .withModule("core.uuid"));
    };

    UuidGenerator generator(failingClock, fixedRandom(std::vector<std::uint8_t>(10, 0)));

    const auto generated = generator.generateV7();

    ASSERT_FALSE(generated);
    EXPECT_EQ(generated.error().code(), ErrorCode::ResourceUnavailable);
}

TEST(UuidGeneratorTests, ReportsMissingSources)
{
    UuidGenerator generator(TimestampSource{}, RandomSource{});

    const auto version7 = generator.generateV7();
    const auto version4 = generator.generateV4();

    ASSERT_FALSE(version7);
    EXPECT_EQ(version7.error().code(), ErrorCode::InternalFailure);

    ASSERT_FALSE(version4);
    EXPECT_EQ(version4.error().code(), ErrorCode::InternalFailure);
}

TEST(UuidGeneratorTests, GeneratesVersionFourWithRfcVariant)
{
    UuidGenerator generator(TimestampSource{}, sequentialRandom());

    const auto first = generator.generateV4();
    const auto second = generator.generateV4();

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    EXPECT_EQ(first.value().version(), 4U);
    EXPECT_TRUE(first.value().hasRfcVariant());
    EXPECT_EQ(first.value().toString().size(), Uuid::kStringLength);
    EXPECT_EQ(second.value().version(), 4U);
    EXPECT_TRUE(second.value().hasRfcVariant());
    EXPECT_NE(first.value(), second.value());
}

TEST(UuidGeneratorTests, VersionFourMasksOnlyVersionAndVariantBits)
{
    UuidGenerator generator(TimestampSource{},
                            fixedRandom(std::vector<std::uint8_t>(16, 0xFF)));

    const auto generated = generator.generateV4();

    ASSERT_TRUE(generated);

    const Uuid::Bytes &bytes = generated.value().bytes();
    EXPECT_EQ(bytes[6], 0x4F);
    EXPECT_EQ(bytes[8], 0xBF);
    EXPECT_EQ(bytes[0], 0xFF);
    EXPECT_EQ(bytes[1], 0xFF);
    EXPECT_EQ(bytes[15], 0xFF);
}

TEST(UuidGeneratorTests, ConcurrentGenerationProducesUniqueValues)
{
    constexpr int kThreadCount = 4;
    constexpr int kValuesPerThread = 250;

    UuidGenerator generator;
    std::mutex resultMutex;
    std::vector<Uuid> results;
    std::atomic<int> failures{0};

    std::vector<std::thread> threads;
    threads.reserve(kThreadCount);

    for (int threadIndex = 0; threadIndex < kThreadCount; ++threadIndex)
    {
        threads.emplace_back(
            [&generator, &resultMutex, &results, &failures]()
            {
                std::vector<Uuid> local;
                local.reserve(kValuesPerThread);

                for (int index = 0; index < kValuesPerThread; ++index)
                {
                    const auto generated = generator.generateV7();

                    if (!generated)
                    {
                        failures.fetch_add(1);
                        continue;
                    }

                    local.push_back(generated.value());
                }

                const std::lock_guard<std::mutex> lock(resultMutex);
                results.insert(results.end(), local.begin(), local.end());
            });
    }

    for (std::thread &thread : threads)
    {
        thread.join();
    }

    EXPECT_EQ(failures.load(), 0);
    EXPECT_EQ(results.size(),
              static_cast<std::size_t>(kThreadCount * kValuesPerThread));

    const std::unordered_set<Uuid> unique(results.begin(), results.end());
    EXPECT_EQ(unique.size(), results.size());

    for (const Uuid &uuid : results)
    {
        EXPECT_EQ(uuid.version(), 7U);
        EXPECT_TRUE(uuid.hasRfcVariant());
    }
}

TEST(UuidGeneratorTests, ConvenienceFunctionsUseDefaultSources)
{
    const auto version7 = keymist::core::uuid::generateV7();
    const auto version4 = keymist::core::uuid::generateV4();

    ASSERT_TRUE(version7);
    ASSERT_TRUE(version4);

    EXPECT_EQ(version7.value().version(), 7U);
    EXPECT_TRUE(version7.value().hasRfcVariant());
    EXPECT_EQ(version4.value().version(), 4U);
    EXPECT_TRUE(version4.value().hasRfcVariant());
}

} // namespace
