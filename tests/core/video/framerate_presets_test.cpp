#include "keymist/core/video/VideoStandards.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/types/Rational.h"

#include <gtest/gtest.h>

#include <set>
#include <string>
#include <string_view>

namespace
{

using keymist::core::time::FrameRate;
using keymist::core::video::exactFrameRateLabel;
using keymist::core::video::findFrameRatePreset;
using keymist::core::video::frameRateDisplayLabel;
using keymist::core::video::frameRatePresets;
using keymist::core::video::FrameRateCategory;
using keymist::core::video::hasCategory;

TEST(FrameRatePresetTests, ProvidesTwelveBuiltInRates)
{
    const auto presets = frameRatePresets();

    EXPECT_EQ(presets.size(), 12U);
}

TEST(FrameRatePresetTests, UsesUniqueStableIdsAndDisplayNames)
{
    std::set<std::string_view> ids;
    std::set<std::string_view> names;

    for (const auto &preset : frameRatePresets())
    {
        EXPECT_FALSE(preset.id.empty());
        EXPECT_FALSE(preset.displayName.empty());
        EXPECT_TRUE(preset.rate.isValid());
        EXPECT_TRUE(ids.insert(preset.id).second);
        EXPECT_TRUE(names.insert(preset.displayName).second);
    }
}

TEST(FrameRatePresetTests, PreservesExactFractionalRates)
{
    const auto film = findFrameRatePreset("film_23_976");
    const auto ntsc = findFrameRatePreset("ntsc_29_97");
    const auto hfr = findFrameRatePreset("ntsc_119_88");

    ASSERT_NE(film, nullptr);
    ASSERT_NE(ntsc, nullptr);
    ASSERT_NE(hfr, nullptr);

    EXPECT_EQ(film->rate.framesPerSecond(),
              keymist::core::types::Rational::fromFraction(24000, 1001).value());
    EXPECT_EQ(ntsc->rate.framesPerSecond(),
              keymist::core::types::Rational::fromFraction(30000, 1001).value());
    EXPECT_EQ(hfr->rate.framesPerSecond(),
              keymist::core::types::Rational::fromFraction(120000, 1001).value());
}

TEST(FrameRatePresetTests, PreservesIntegerRates)
{
    EXPECT_EQ(findFrameRatePreset("film_24")->rate, FrameRate::film24());
    EXPECT_EQ(findFrameRatePreset("film_48")->rate, FrameRate::rate48());
    EXPECT_EQ(findFrameRatePreset("hfr_100")->rate, FrameRate::rate100());
    EXPECT_EQ(findFrameRatePreset("hfr_120")->rate, FrameRate::rate120());
}

TEST(FrameRatePresetTests, GroupsRatesByCategory)
{
    const auto cinema = findFrameRatePreset("film_24");
    const auto standard = findFrameRatePreset("video_30");
    const auto high = findFrameRatePreset("hfr_120");
    const auto shared = findFrameRatePreset("pal_25");

    ASSERT_NE(cinema, nullptr);
    ASSERT_NE(standard, nullptr);
    ASSERT_NE(high, nullptr);
    ASSERT_NE(shared, nullptr);

    EXPECT_TRUE(hasCategory(cinema->categories, FrameRateCategory::Cinema));
    EXPECT_FALSE(
        hasCategory(cinema->categories, FrameRateCategory::StandardVideo));
    EXPECT_TRUE(
        hasCategory(standard->categories, FrameRateCategory::StandardVideo));
    EXPECT_TRUE(
        hasCategory(high->categories, FrameRateCategory::HighFrameRate));
    EXPECT_TRUE(hasCategory(shared->categories, FrameRateCategory::Cinema));
    EXPECT_TRUE(
        hasCategory(shared->categories, FrameRateCategory::StandardVideo));
}

TEST(FrameRatePresetTests, FindsByIdAndExactRate)
{
    const auto byId = findFrameRatePreset("video_60");
    const auto byRate = findFrameRatePreset(FrameRate::rate60());
    const auto unknown = findFrameRatePreset("not_a_rate");

    ASSERT_NE(byId, nullptr);
    ASSERT_NE(byRate, nullptr);
    EXPECT_EQ(byId, byRate);
    EXPECT_EQ(byId->id, std::string_view("video_60"));
    EXPECT_EQ(unknown, nullptr);
}

TEST(FrameRatePresetTests, FormatsExactAndDisplayLabels)
{
    EXPECT_EQ(exactFrameRateLabel(FrameRate::film23_976()),
              "24000/1001 fps");
    EXPECT_EQ(exactFrameRateLabel(FrameRate::rate30()), "30 fps");
    EXPECT_EQ(frameRateDisplayLabel(FrameRate::film23_976()), "23.976 fps");
    EXPECT_EQ(frameRateDisplayLabel(FrameRate::ntsc29_97()), "29.97 fps");
    EXPECT_EQ(frameRateDisplayLabel(FrameRate::ntsc119_88()), "119.88 fps");
}

TEST(FrameRatePresetTests, FormatsCustomRatesWithoutPresetLookup)
{
    const auto fifteen = FrameRate::fromFraction(15, 1);
    const auto custom = FrameRate::fromFraction(15000, 1001);

    ASSERT_TRUE(fifteen);
    ASSERT_TRUE(custom);

    EXPECT_EQ(frameRateDisplayLabel(fifteen.value()), "15 fps");
    EXPECT_EQ(exactFrameRateLabel(custom.value()), "15000/1001 fps");
    EXPECT_EQ(frameRateDisplayLabel(custom.value()), "15000/1001 fps");
}

TEST(FrameRatePresetTests, RejectsInvalidRateLabels)
{
    EXPECT_EQ(exactFrameRateLabel(FrameRate{}), "invalid fps");
    EXPECT_EQ(frameRateDisplayLabel(FrameRate{}), "invalid fps");
}

} // namespace
