#include "keymist/core/types/Ids.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <type_traits>
#include <unordered_set>
#include <utility>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::ClipId;
using keymist::core::types::EffectId;
using keymist::core::types::MediaId;
using keymist::core::types::ProjectId;
using keymist::core::types::TrackId;

// The tag parameter must make each identifier a distinct type. These checks
// fail at compile time if the identifiers ever become interchangeable.
static_assert(!std::is_same_v<ProjectId, MediaId>);
static_assert(!std::is_constructible_v<ProjectId, MediaId>);
static_assert(!std::is_assignable_v<ProjectId &, MediaId>);
static_assert(!std::is_convertible_v<MediaId, ProjectId>);
static_assert(std::is_trivially_copyable_v<ProjectId>);
static_assert(std::is_nothrow_copy_constructible_v<ProjectId>);
static_assert(std::is_nothrow_move_constructible_v<ProjectId>);

TEST(IdTests, DefaultsToInvalid)
{
    const ProjectId id;

    EXPECT_FALSE(id.isValid());
    EXPECT_EQ(id.value(), std::uint64_t{0});
}

TEST(IdTests, RejectsZeroValue)
{
    const auto id = ProjectId::fromValue(0);

    ASSERT_FALSE(id);
    EXPECT_EQ(id.error().code(), ErrorCode::InvalidArgument);
}

TEST(IdTests, AcceptsNonZeroValue)
{
    const auto id = ProjectId::fromValue(42);

    ASSERT_TRUE(id);
    EXPECT_TRUE(id.value().isValid());
    EXPECT_EQ(id.value().value(), std::uint64_t{42});
}

TEST(IdTests, ComparesValues)
{
    const auto first = ProjectId::fromValue(1);
    const auto second = ProjectId::fromValue(2);
    const auto same = ProjectId::fromValue(1);

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(same);

    EXPECT_EQ(first.value(), same.value());
    EXPECT_NE(first.value(), second.value());
    EXPECT_LT(first.value(), second.value());
}

TEST(IdTests, PreservesValueAcrossCopyAndMove)
{
    const auto original = ClipId::fromValue(7);
    ASSERT_TRUE(original);

    const ClipId copy = original.value();
    ClipId source = original.value();
    ClipId moved = std::move(source);

    EXPECT_EQ(copy.value(), std::uint64_t{7});
    EXPECT_EQ(moved.value(), std::uint64_t{7});
}

TEST(IdTests, GeneratesValidDistinctIdentifiers)
{
    const ProjectId first = ProjectId::generate();
    const ProjectId second = ProjectId::generate();

    EXPECT_TRUE(first.isValid());
    EXPECT_TRUE(second.isValid());
    EXPECT_NE(first, second);
}

TEST(IdTests, GeneratedIdentifiersAreUniqueInBulk)
{
    std::unordered_set<std::uint64_t> values;

    for (int index = 0; index < 1000; ++index)
    {
        const TrackId id = TrackId::generate();
        EXPECT_TRUE(id.isValid());
        EXPECT_TRUE(values.insert(id.value()).second);
    }
}

TEST(IdTests, HashMatchesUnderlyingValue)
{
    const auto id = EffectId::fromValue(99);
    ASSERT_TRUE(id);

    EXPECT_EQ(std::hash<EffectId>{}(id.value()),
              std::hash<std::uint64_t>{}(std::uint64_t{99}));
}

} // namespace
