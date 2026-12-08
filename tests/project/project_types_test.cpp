#include "keymist/project/ProjectTypes.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Ids.h"

#include <gtest/gtest.h>

#include <string>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::MediaBinId;
using keymist::project::isKnownTrackType;
using keymist::project::isValidObjectName;
using keymist::project::kMaxObjectNameLength;
using keymist::project::toString;
using keymist::project::TrackType;
using keymist::project::validateObjectName;

TEST(ProjectTypes, AcceptsOrdinaryNames)
{
    EXPECT_TRUE(isValidObjectName("Project"));
    EXPECT_TRUE(isValidObjectName("Sequence 1"));
    EXPECT_TRUE(isValidObjectName("A"));
    EXPECT_TRUE(isValidObjectName(std::string(kMaxObjectNameLength, 'a')));
    EXPECT_TRUE(isValidObjectName("unicodé"));
}

TEST(ProjectTypes, RejectsInvalidNames)
{
    EXPECT_FALSE(isValidObjectName(""));
    EXPECT_FALSE(isValidObjectName(std::string(kMaxObjectNameLength + 1, 'a')));
    EXPECT_FALSE(isValidObjectName(" leading"));
    EXPECT_FALSE(isValidObjectName("trailing "));
    EXPECT_FALSE(isValidObjectName("   "));
    EXPECT_FALSE(isValidObjectName("tab\tname"));
    EXPECT_FALSE(isValidObjectName(std::string("nul\0name", 8)));
}

TEST(ProjectTypes, ReportsInvalidNameAsInvalidArgument)
{
    const auto empty = validateObjectName("", "sequence");
    ASSERT_TRUE(empty.hasError());
    EXPECT_EQ(empty.error().code(), ErrorCode::InvalidArgument);

    const auto tooLong =
        validateObjectName(std::string(kMaxObjectNameLength + 1, 'a'),
                           "sequence");
    ASSERT_TRUE(tooLong.hasError());
    EXPECT_EQ(tooLong.error().code(), ErrorCode::InvalidArgument);

    const auto valid = validateObjectName("Sequence 1", "sequence");
    EXPECT_TRUE(valid);
}

TEST(ProjectTypes, StringFormsCoverEveryKnownValue)
{
    EXPECT_EQ(toString(TrackType::Video), "Video");
    EXPECT_EQ(toString(TrackType::Audio), "Audio");
}

TEST(ProjectTypes, EnumPredicatesAcceptKnownValues)
{
    EXPECT_TRUE(isKnownTrackType(TrackType::Video));
    EXPECT_TRUE(isKnownTrackType(TrackType::Audio));
}

TEST(ProjectTypes, MediaBinIdentityIsStableAndDistinct)
{
    const auto first = MediaBinId::generate();
    const auto second = MediaBinId::generate();

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    EXPECT_TRUE(first.value().isValid());
    EXPECT_TRUE(second.value().isValid());
    EXPECT_NE(first.value(), second.value());

    const auto roundTrip =
        MediaBinId::fromUuid(first.value().uuid());
    ASSERT_TRUE(roundTrip);
    EXPECT_EQ(roundTrip.value(), first.value());
}

} // namespace
