#include "keymist/core/video/VideoStandards.h"

#include "keymist/core/time/FrameRate.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/core/video/VideoResolution.h"

#include <gtest/gtest.h>

#include <set>
#include <string_view>

namespace
{

using keymist::core::video::findVideoProfile;
using keymist::core::video::ProfileUsage;
using keymist::core::video::VideoProfile;
using keymist::core::video::videoProfiles;

TEST(VideoProfileTests, ProvidesBuiltInProfiles)
{
    EXPECT_EQ(videoProfiles().size(), 10U);
}

TEST(VideoProfileTests, UsesUniqueStableIdsAndDisplayNames)
{
    std::set<std::string_view> ids;
    std::set<std::string_view> names;

    for (const auto &profile : videoProfiles())
    {
        EXPECT_FALSE(profile.id.empty());
        EXPECT_FALSE(profile.displayName.empty());
        EXPECT_TRUE(profile.format.isValid());
        EXPECT_TRUE(ids.insert(profile.id).second);
        EXPECT_TRUE(names.insert(profile.displayName).second);
    }
}

TEST(VideoProfileTests, FindsPrimaryFullHdProfile)
{
    const VideoProfile *profile = findVideoProfile("hd_1080p_30_bt709");

    ASSERT_NE(profile, nullptr);
    EXPECT_EQ(profile->format.resolution().width(), 1920);
    EXPECT_EQ(profile->format.resolution().height(), 1080);
    EXPECT_EQ(profile->format.frameRate(),
              keymist::core::time::FrameRate::rate30());
    EXPECT_TRUE(profile->format.scan().isProgressive());
    EXPECT_TRUE(profile->format.pixelAspectRatio().isSquare());
    EXPECT_EQ(profile->format.colorimetry(),
              keymist::core::video::Colorimetry::Bt709);
    EXPECT_EQ(profile->usage, ProfileUsage::General);
}

TEST(VideoProfileTests, FindsCinemaAndUhdProfiles)
{
    const VideoProfile *cinema = findVideoProfile("hd_1080p_23_976_bt709");
    const VideoProfile *uhd = findVideoProfile("uhd_2160p_60_bt2020");
    const VideoProfile *hdr = findVideoProfile("uhd_2160p_60_bt2100_pq");

    ASSERT_NE(cinema, nullptr);
    EXPECT_EQ(cinema->format.frameRate(),
              keymist::core::time::FrameRate::film23_976());
    EXPECT_EQ(cinema->usage, ProfileUsage::Cinema);

    ASSERT_NE(uhd, nullptr);
    EXPECT_EQ(uhd->format.resolution().width(), 3840);
    EXPECT_EQ(uhd->format.resolution().height(), 2160);
    EXPECT_EQ(uhd->format.colorimetry(),
              keymist::core::video::Colorimetry::Bt2020);
    EXPECT_EQ(uhd->usage, ProfileUsage::Uhd);

    ASSERT_NE(hdr, nullptr);
    EXPECT_EQ(hdr->format.colorimetry(),
              keymist::core::video::Colorimetry::Bt2100Pq);
    EXPECT_TRUE(keymist::core::video::isHdrColorimetry(
        hdr->format.colorimetry()));
}

TEST(VideoProfileTests, IncludesVerticalAndSquareProfiles)
{
    const VideoProfile *vertical =
        findVideoProfile("vertical_1080x1920_60");
    const VideoProfile *square = findVideoProfile("square_1080x1080_30");

    ASSERT_NE(vertical, nullptr);
    EXPECT_TRUE(vertical->format.resolution().isPortrait());
    EXPECT_EQ(vertical->usage, ProfileUsage::Vertical);

    ASSERT_NE(square, nullptr);
    EXPECT_TRUE(square->format.resolution().isSquare());
    EXPECT_EQ(square->usage, ProfileUsage::Square);
}

TEST(VideoProfileTests, AllProfilesUseValidProgressiveMetadata)
{
    for (const auto &profile : videoProfiles())
    {
        EXPECT_TRUE(profile.format.scan().isProgressive());
        EXPECT_TRUE(profile.format.pixelAspectRatio().isSquare());
    }
}

TEST(VideoProfileTests, RejectsUnknownProfileIds)
{
    EXPECT_EQ(findVideoProfile("not_a_profile"), nullptr);
}

TEST(VideoProfileTests, ProvidesStableUsageLabels)
{
    EXPECT_EQ(keymist::core::video::toString(ProfileUsage::General),
              "General");
    EXPECT_EQ(keymist::core::video::toString(ProfileUsage::Cinema), "Cinema");
    EXPECT_EQ(keymist::core::video::toString(ProfileUsage::Broadcast),
              "Broadcast");
    EXPECT_EQ(keymist::core::video::toString(ProfileUsage::Uhd), "Uhd");
}

} // namespace
