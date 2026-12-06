#include "keymist/core/video/VideoFormat.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/video/AspectRatio.h"
#include "keymist/core/video/ScanMode.h"
#include "keymist/core/video/VideoResolution.h"

#include <gtest/gtest.h>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::FrameRate;
using keymist::core::video::AspectRatio;
using keymist::core::video::Colorimetry;
using keymist::core::video::FrameRateMode;
using keymist::core::video::PixelAspectRatio;
using keymist::core::video::SourceVideoInfo;
using keymist::core::video::VideoFormat;
using keymist::core::video::VideoResolution;
using keymist::core::video::VideoScan;

VideoFormat format(VideoResolution resolution, FrameRate rate,
                   Colorimetry colorimetry = Colorimetry::Unspecified)
{
    const auto result = VideoFormat::create(
        resolution, rate, VideoScan::progressive(),
        PixelAspectRatio::squarePixels(), colorimetry);
    EXPECT_TRUE(result);
    return result.valueOr(VideoFormat{});
}

TEST(VideoFormatTests, DefaultsToInvalidFormat)
{
    const VideoFormat value;

    EXPECT_FALSE(value.isValid());
    EXPECT_FALSE(value.resolution().isValid());
    EXPECT_FALSE(value.frameRate().isValid());
    EXPECT_FALSE(value.pixelAspectRatio().isValid());
}

TEST(VideoFormatTests, CreatesValidatedFormat)
{
    const VideoFormat value =
        format(VideoResolution::fhd1080p(), FrameRate::rate30(),
               Colorimetry::Bt709);

    EXPECT_TRUE(value.isValid());
    EXPECT_EQ(value.resolution(), VideoResolution::fhd1080p());
    EXPECT_EQ(value.frameRate(), FrameRate::rate30());
    EXPECT_TRUE(value.scan().isProgressive());
    EXPECT_TRUE(value.pixelAspectRatio().isSquare());
    EXPECT_EQ(value.colorimetry(), Colorimetry::Bt709);
}

TEST(VideoFormatTests, ProvidesDefaultHd1080p30)
{
    const VideoFormat value = VideoFormat::defaultHd1080p30();

    EXPECT_TRUE(value.isValid());
    EXPECT_EQ(value.resolution(), VideoResolution::fhd1080p());
    EXPECT_EQ(value.frameRate(), FrameRate::rate30());
    EXPECT_TRUE(value.scan().isProgressive());
    EXPECT_TRUE(value.pixelAspectRatio().isSquare());
    EXPECT_EQ(value.colorimetry(), Colorimetry::Bt709);
}

TEST(VideoFormatTests, AcceptsInterlacedAndPsfMetadata)
{
    const auto interlaced = VideoScan::interlaced(
        keymist::core::video::FieldOrder::TopFieldFirst);
    ASSERT_TRUE(interlaced);

    const auto interlacedFormat = VideoFormat::create(
        VideoResolution::fhd1080p(), FrameRate::pal25(), interlaced.value());
    const auto psfFormat = VideoFormat::create(
        VideoResolution::fhd1080p(), FrameRate::pal25(), VideoScan::psf());

    ASSERT_TRUE(interlacedFormat);
    EXPECT_TRUE(interlacedFormat.value().scan().isInterlaced());
    ASSERT_TRUE(psfFormat);
    EXPECT_TRUE(psfFormat.value().scan().isPsf());
}

TEST(VideoFormatTests, RejectsInvalidResolution)
{
    const auto result = VideoFormat::create(
        VideoResolution{}, FrameRate::rate30(), VideoScan::progressive());

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoFormatTests, RejectsInvalidFrameRate)
{
    const auto result = VideoFormat::create(
        VideoResolution::fhd1080p(), FrameRate{}, VideoScan::progressive());

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoFormatTests, RejectsInvalidPixelAspectRatio)
{
    const auto result = VideoFormat::create(
        VideoResolution::fhd1080p(), FrameRate::rate30(),
        VideoScan::progressive(), PixelAspectRatio{});

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoFormatTests, RejectsUnknownColorimetry)
{
    const auto result = VideoFormat::create(
        VideoResolution::fhd1080p(), FrameRate::rate30(),
        VideoScan::progressive(), PixelAspectRatio::squarePixels(),
        static_cast<Colorimetry>(99));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoFormatTests, DerivesWidescreenDisplayAspectRatio)
{
    const auto ratio = VideoFormat::defaultHd1080p30().displayAspectRatio();

    ASSERT_TRUE(ratio);
    EXPECT_EQ(ratio.value(), AspectRatio::widescreen16x9());
}

TEST(VideoFormatTests, DerivesPortraitDisplayAspectRatio)
{
    const VideoFormat value =
        format(VideoResolution::portrait1080x1920(), FrameRate::rate60());

    const auto ratio = value.displayAspectRatio();

    ASSERT_TRUE(ratio);
    EXPECT_EQ(ratio.value(), AspectRatio::vertical9x16());
}

TEST(VideoFormatTests, DerivesClassicDisplayAspectRatio)
{
    const auto resolution = VideoResolution::fromDimensions(1440, 1080);
    ASSERT_TRUE(resolution);

    const VideoFormat value = format(resolution.value(), FrameRate::film24());
    const auto ratio = value.displayAspectRatio();

    ASSERT_TRUE(ratio);
    EXPECT_EQ(ratio.value(), AspectRatio::classic4x3());
}

TEST(VideoFormatTests, CombinesPixelAspectRatioWithDisplayRatio)
{
    const auto pixelRatio = PixelAspectRatio::fromFraction(2, 1);
    ASSERT_TRUE(pixelRatio);

    const auto created = VideoFormat::create(
        VideoResolution::fhd1080p(), FrameRate::rate30(),
        VideoScan::progressive(), pixelRatio.value());
    ASSERT_TRUE(created);

    const auto ratio = created.value().displayAspectRatio();
    ASSERT_TRUE(ratio);

    const auto expected = AspectRatio::fromFraction(32, 9);
    ASSERT_TRUE(expected);
    EXPECT_EQ(ratio.value(), expected.value());
}

TEST(VideoFormatTests, RejectsDisplayAspectRatioForInvalidFormat)
{
    const auto ratio = VideoFormat{}.displayAspectRatio();

    ASSERT_FALSE(ratio);
    EXPECT_EQ(ratio.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoFormatTests, ComparesEqualFormats)
{
    const VideoFormat first = VideoFormat::defaultHd1080p30();
    const VideoFormat second = VideoFormat::defaultHd1080p30();
    const VideoFormat different =
        format(VideoResolution::hd720p(), FrameRate::rate30());

    EXPECT_EQ(first, second);
    EXPECT_NE(first, different);
}

TEST(SourceVideoInfoTests, CreatesConstantVariableAndUnknownModes)
{
    const auto constant = SourceVideoInfo::create(
        VideoFormat::defaultHd1080p30(), FrameRateMode::Constant);
    const auto variable = SourceVideoInfo::create(
        VideoFormat::defaultHd1080p30(), FrameRateMode::Variable);
    const auto unknown = SourceVideoInfo::create(
        VideoFormat::defaultHd1080p30(), FrameRateMode::Unknown);

    ASSERT_TRUE(constant);
    EXPECT_TRUE(constant.value().isValid());
    EXPECT_TRUE(constant.value().isConstantFrameRate());
    EXPECT_FALSE(constant.value().isVariableFrameRate());

    ASSERT_TRUE(variable);
    EXPECT_TRUE(variable.value().isVariableFrameRate());
    EXPECT_FALSE(variable.value().isConstantFrameRate());

    ASSERT_TRUE(unknown);
    EXPECT_FALSE(unknown.value().isVariableFrameRate());
    EXPECT_FALSE(unknown.value().isConstantFrameRate());
}

TEST(SourceVideoInfoTests, RejectsInvalidFormatAndMode)
{
    const auto invalidFormat =
        SourceVideoInfo::create(VideoFormat{}, FrameRateMode::Constant);
    const auto invalidMode = SourceVideoInfo::create(
        VideoFormat::defaultHd1080p30(), static_cast<FrameRateMode>(99));

    ASSERT_FALSE(invalidFormat);
    EXPECT_EQ(invalidFormat.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(invalidMode);
    EXPECT_EQ(invalidMode.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoFormatTests, ProvidesStableMetadataLabels)
{
    EXPECT_EQ(keymist::core::video::toString(Colorimetry::Bt709), "BT.709");
    EXPECT_EQ(keymist::core::video::toString(Colorimetry::Bt2100Pq),
              "BT.2100 PQ");
    EXPECT_EQ(keymist::core::video::toString(FrameRateMode::Variable),
              "Variable");
}

} // namespace
