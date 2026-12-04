#include "keymist/core/types/Ids.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/uuid/Uuid.h"

#include <gtest/gtest.h>

#include <functional>
#include <type_traits>
#include <unordered_set>
#include <utility>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::ClipId;
using keymist::core::types::EffectId;
using keymist::core::types::KeyframeId;
using keymist::core::types::MediaId;
using keymist::core::types::ProjectId;
using keymist::core::types::SequenceId;
using keymist::core::types::TrackId;
using keymist::core::uuid::Uuid;

constexpr const char *kSampleUuidText =
    "01890c2a-7b3c-7def-8abc-0123456789ab";

// The tag parameter must make each identifier a distinct type. These checks
// fail at compile time if the identifiers ever become interchangeable.
static_assert(!std::is_same_v<ProjectId, MediaId>);
static_assert(!std::is_same_v<ClipId, KeyframeId>);
static_assert(!std::is_same_v<SequenceId, TrackId>);
static_assert(!std::is_constructible_v<ProjectId, MediaId>);
static_assert(!std::is_assignable_v<ProjectId &, MediaId>);
static_assert(!std::is_convertible_v<MediaId, ProjectId>);
static_assert(std::is_trivially_copyable_v<ProjectId>);
static_assert(std::is_nothrow_copy_constructible_v<ProjectId>);
static_assert(std::is_nothrow_move_constructible_v<ProjectId>);

TEST(IdTests, DefaultsToInvalidNil)
{
    const ProjectId id;

    EXPECT_FALSE(id.isValid());
    EXPECT_TRUE(id.uuid().isNil());
    EXPECT_EQ(id.uuid(), Uuid{});
}

TEST(IdTests, RejectsNilUuid)
{
    const auto id = ProjectId::fromUuid(Uuid{});

    ASSERT_FALSE(id);
    EXPECT_EQ(id.error().code(), ErrorCode::InvalidArgument);
}

TEST(IdTests, WrapsAndPreservesUuid)
{
    const auto parsed = Uuid::parse(kSampleUuidText);
    ASSERT_TRUE(parsed);

    const auto id = ClipId::fromUuid(parsed.value());
    ASSERT_TRUE(id);

    EXPECT_TRUE(id.value().isValid());
    EXPECT_EQ(id.value().uuid(), parsed.value());
    EXPECT_EQ(id.value().uuid().bytes(), parsed.value().bytes());
    EXPECT_EQ(id.value().toString(), kSampleUuidText);
}

TEST(IdTests, PreservesNonRfcUuidForLoadedData)
{
    const auto parsed = Uuid::parse("ffffffff-ffff-ffff-ffff-ffffffffffff");
    ASSERT_TRUE(parsed);

    const auto id = MediaId::fromUuid(parsed.value());
    ASSERT_TRUE(id);
    EXPECT_EQ(id.value().uuid(), parsed.value());
    EXPECT_FALSE(id.value().uuid().hasRfcVariant());
}

TEST(IdTests, GeneratesVersionSevenUuid)
{
    const auto first = ProjectId::generate();
    const auto second = ProjectId::generate();

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    EXPECT_TRUE(first.value().isValid());
    EXPECT_FALSE(first.value().uuid().isNil());
    EXPECT_EQ(first.value().uuid().version(), 7U);
    EXPECT_TRUE(first.value().uuid().hasRfcVariant());
    EXPECT_NE(first.value(), second.value());
}

TEST(IdTests, ComparesValues)
{
    const auto firstText = Uuid::parse("00000000-0000-4000-8000-000000000001");
    const auto secondText = Uuid::parse("00000000-0000-4000-8000-000000000002");
    ASSERT_TRUE(firstText);
    ASSERT_TRUE(secondText);

    const auto first = ProjectId::fromUuid(firstText.value());
    const auto second = ProjectId::fromUuid(secondText.value());
    const auto same = ProjectId::fromUuid(firstText.value());

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(same);

    EXPECT_EQ(first.value(), same.value());
    EXPECT_NE(first.value(), second.value());
    EXPECT_LT(first.value(), second.value());
}

TEST(IdTests, PreservesValueAcrossCopyAndMove)
{
    const auto parsed = Uuid::parse(kSampleUuidText);
    ASSERT_TRUE(parsed);
    const auto original = EffectId::fromUuid(parsed.value());
    ASSERT_TRUE(original);

    const EffectId copy = original.value();
    EffectId source = original.value();
    EffectId moved = std::move(source);

    EXPECT_EQ(copy.uuid(), parsed.value());
    EXPECT_EQ(moved.uuid(), parsed.value());
}

TEST(IdTests, GeneratedIdentifiersAreUniqueInBulk)
{
    std::unordered_set<ProjectId> values;

    for (int index = 0; index < 1000; ++index)
    {
        const auto id = ProjectId::generate();
        ASSERT_TRUE(id) << "generation failed at index " << index;
        EXPECT_TRUE(values.insert(id.value()).second);
    }
}

TEST(IdTests, HashMatchesUnderlyingUuid)
{
    const auto parsed = Uuid::parse(kSampleUuidText);
    ASSERT_TRUE(parsed);
    const auto id = KeyframeId::fromUuid(parsed.value());
    ASSERT_TRUE(id);

    EXPECT_EQ(std::hash<KeyframeId>{}(id.value()),
              std::hash<Uuid>{}(parsed.value()));
}

TEST(IdTests, WorksInUnorderedContainers)
{
    const auto parsed = Uuid::parse(kSampleUuidText);
    ASSERT_TRUE(parsed);
    const auto id = SequenceId::fromUuid(parsed.value());
    ASSERT_TRUE(id);

    std::unordered_set<SequenceId> ids;
    EXPECT_TRUE(ids.insert(id.value()).second);
    EXPECT_FALSE(ids.insert(id.value()).second);
    EXPECT_EQ(ids.size(), 1U);
    EXPECT_EQ(ids.count(id.value()), 1U);
}

} // namespace
