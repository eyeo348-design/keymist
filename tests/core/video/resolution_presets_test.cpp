#include "keymist/core/video/VideoStandards.h"

#include "keymist/core/video/VideoResolution.h"

#include <gtest/gtest.h>

#include <set>
#include <string_view>

namespace
{

using keymist::core::video::findResolutionPreset;
using keymist::core::video::ResolutionOrientation;
using keymist::core::video::resolutionPresets;
using keymist::core::video::VideoResolution;

TEST(ResolutionPresetTests, ProvidesElevenBuiltInResolutions)
{
    EXPECT_EQ(resolutionPresets().size(), 11U);
}

TEST(ResolutionPresetTests, UsesUniqueStableIdsAndDisplayNames)
{
    std::set<std::string_view> ids;
    std::set<std::string_view> names;

    for (const auto &preset : resolutionPresets())
    {
        EXPECT_FALSE(preset.id.empty());
        EXPECT_FALSE(preset.displayName.empty());
        EXPECT_TRUE(preset.resolution.isValid());
        EXPECT_TRUE(ids.insert(preset.id).second);
        EXPECT_TRUE(names.insert(preset.displayName).second);
    }
}

TEST(ResolutionPresetTests, PreservesOrientationMetadata)
{
    for (const auto &preset : resolutionPresets())
    {
        switch (preset.orientation)
        {
        case ResolutionOrientation::Landscape:
            EXPECT_TRUE(preset.resolution.isLandscape());
            break;
        case ResolutionOrientation::Portrait:
            EXPECT_TRUE(preset.resolution.isPortrait());
            break;
        case ResolutionOrientation::Square:
            EXPECT_TRUE(preset.resolution.isSquare());
            break;
        }
    }
}

TEST(ResolutionPresetTests, FindsById)
{
    const auto preset = findResolutionPreset("landscape_1920x1080");

    ASSERT_NE(preset, nullptr);
    EXPECT_EQ(preset->resolution, VideoResolution::fhd1080p());
    EXPECT_EQ(preset->orientation, ResolutionOrientation::Landscape);
    EXPECT_EQ(findResolutionPreset("not_a_resolution"), nullptr);
}

TEST(ResolutionPresetTests, IncludesLandscapePortraitAndSquarePresets)
{
    bool hasLandscape = false;
    bool hasPortrait = false;
    bool hasSquare = false;

    for (const auto &preset : resolutionPresets())
    {
        hasLandscape = hasLandscape ||
                       preset.orientation == ResolutionOrientation::Landscape;
        hasPortrait = hasPortrait ||
                      preset.orientation == ResolutionOrientation::Portrait;
        hasSquare = hasSquare ||
                    preset.orientation == ResolutionOrientation::Square;
    }

    EXPECT_TRUE(hasLandscape);
    EXPECT_TRUE(hasPortrait);
    EXPECT_TRUE(hasSquare);
}

TEST(ResolutionPresetTests, CoversPrimaryFullHdTarget)
{
    const auto preset = findResolutionPreset("landscape_1920x1080");

    ASSERT_NE(preset, nullptr);
    EXPECT_EQ(preset->resolution.width(), 1920);
    EXPECT_EQ(preset->resolution.height(), 1080);
}

} // namespace
