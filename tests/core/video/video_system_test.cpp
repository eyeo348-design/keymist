#include "keymist/core/video/VideoSystem.h"

#include <gtest/gtest.h>

namespace
{

using namespace keymist::core::video;

TEST(VideoSystemTests, ExposesCompleteSystemThroughOneHeader)
{
    const VideoResolution resolution = VideoResolution::fhd1080p();
    const keymist::core::time::FrameRate rate =
        keymist::core::time::FrameRate::film23_976();
    const VideoScan scan = VideoScan::progressive();
    const PixelAspectRatio pixelAspectRatio =
        PixelAspectRatio::squarePixels();

    const auto format = VideoFormat::create(resolution, rate, scan,
                                            pixelAspectRatio,
                                            Colorimetry::Bt709);
    ASSERT_TRUE(format);

    const auto aspect = format.value().displayAspectRatio();
    ASSERT_TRUE(aspect);
    EXPECT_EQ(aspect.value(), AspectRatio::widescreen16x9());

    const auto sequence = SequenceConfig::create(format.value());
    ASSERT_TRUE(sequence);
    EXPECT_TRUE(sequence.value().isValid());

    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();
    const auto assessment = capabilities.assess(format.value());
    EXPECT_EQ(assessment.status, CapabilityStatus::Supported);

    const auto preset = CustomVideoPreset::create(
        "System Test", format.value());
    ASSERT_TRUE(preset);

    VideoPresetLibrary library;
    ASSERT_TRUE(library.add(preset.value()));
    EXPECT_EQ(library.size(), 1U);

    EXPECT_NE(findVideoProfile("hd_1080p_23_976_bt709"), nullptr);
    EXPECT_NE(findFrameRatePreset("film_23_976"), nullptr);
    EXPECT_NE(findResolutionPreset("landscape_1920x1080"), nullptr);
}

} // namespace
