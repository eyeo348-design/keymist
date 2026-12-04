#include "keymist/core/types/ByteSize.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

namespace
{

using keymist::core::types::ByteSize;

TEST(ByteSizeTests, DefaultsToZero)
{
    const ByteSize size;

    EXPECT_EQ(size.bytes(), std::uint64_t{0});
    EXPECT_TRUE(size.isZero());
}

TEST(ByteSizeTests, StoresExactByteCount)
{
    const ByteSize size = ByteSize::fromBytes(123456789);

    EXPECT_EQ(size.bytes(), std::uint64_t{123456789});
    EXPECT_FALSE(size.isZero());
}

TEST(ByteSizeTests, StoresMaximumByteCount)
{
    const ByteSize size =
        ByteSize::fromBytes(std::numeric_limits<std::uint64_t>::max());

    EXPECT_EQ(size.bytes(), std::numeric_limits<std::uint64_t>::max());
}

TEST(ByteSizeTests, ConvertsToBinaryUnitsForDisplay)
{
    EXPECT_DOUBLE_EQ(ByteSize::fromBytes(1536).kibibytes(), 1.5);
    EXPECT_DOUBLE_EQ(ByteSize::fromBytes(1024 * 1024).mebibytes(), 1.0);
    EXPECT_DOUBLE_EQ(ByteSize::fromBytes(1024 * 1024 * 1024).gibibytes(),
                     1.0);
}

TEST(ByteSizeTests, ComparesByByteCount)
{
    const ByteSize small = ByteSize::fromBytes(100);
    const ByteSize same = ByteSize::fromBytes(100);
    const ByteSize large = ByteSize::fromBytes(101);

    EXPECT_EQ(small, same);
    EXPECT_LT(small, large);
    EXPECT_GT(large, small);
}

} // namespace
