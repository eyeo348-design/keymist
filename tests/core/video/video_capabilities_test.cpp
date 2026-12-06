#include "keymist/core/video/VideoCapabilities.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/video/AspectRatio.h"
#include "keymist/core/video/ScanMode.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/core/video/VideoResolution.h"

#include <gtest/gtest.h>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::FrameRate;
using keymist::core::video::CapabilityStatus;
using keymist::core::video::Colorimetry;
using keymist::core::video::FieldOrder;
using keymist::core::video::PixelAspectRatio;
using keymist::core::video::VideoCapabilities;
using keymist::core::video::VideoFormat;
using keymist::core::video::VideoResolution;
using keymist::core::video::VideoScan;

VideoFormat format(VideoResolution resolution, FrameRate rate,
                   VideoScan scan = VideoScan::progressive(),
                   PixelAspectRatio pixelAspectRatio =
                       PixelAspectRatio::squarePixels(),
                   Colorimetry colorimetry = Colorimetry::Bt709)
{
    const auto result = VideoFormat::create(
        resolution, rate, scan, pixelAspectRatio, colorimetry);
    EXPECT_TRUE(result);
    return result.valueOr(VideoFormat{});
}

TEST(VideoCapabilitiesTests, DefaultsDescribeConservativePipeline)
{
    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();

    EXPECT_TRUE(capabilities.isKnown());
    EXPECT_EQ(capabilities.maxDimension(), 1920);
    EXPECT_EQ(capabilities.maxPixelCount(), 2073600);
    EXPECT_EQ(capabilities.maxFrameRate(), FrameRate::rate60());
    EXPECT_FALSE(capabilities.supportsInterlaced());
    EXPECT_FALSE(capabilities.supportsPsf());
    EXPECT_FALSE(capabilities.supportsNonSquarePixels());
    EXPECT_FALSE(capabilities.supportsHdr());
}

TEST(VideoCapabilitiesTests, SupportsPrimaryFullHdConfiguration)
{
    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();
    const auto assessment =
        capabilities.assess(VideoFormat::defaultHd1080p30());

    EXPECT_TRUE(assessment.isSupported());
    EXPECT_FALSE(assessment.reason.empty());
}

TEST(VideoCapabilitiesTests, SupportsFullHdSixtyAndHdSeventyTwenty)
{
    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();

    const auto fullHd = capabilities.assess(
        format(VideoResolution::fhd1080p(), FrameRate::rate60()));
    const auto hd = capabilities.assess(
        format(VideoResolution::hd720p(), FrameRate::rate60()));

    EXPECT_TRUE(fullHd.isSupported());
    EXPECT_TRUE(hd.isSupported());
}

TEST(VideoCapabilitiesTests, SupportsPortraitAndSquareWithinPixelBudget)
{
    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();

    const auto portrait = capabilities.assess(
        format(VideoResolution::portrait1080x1920(), FrameRate::rate30()));
    const auto square = capabilities.assess(
        format(VideoResolution::square1440(), FrameRate::rate30()));

    EXPECT_TRUE(portrait.isSupported());
    EXPECT_TRUE(square.isSupported());
}

TEST(VideoCapabilitiesTests, ReportsLargeResolutionsAsUnsupported)
{
    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();

    const auto uhd = capabilities.assess(
        format(VideoResolution::uhd2160p(), FrameRate::rate30()));
    const auto qhd = capabilities.assess(
        format(VideoResolution::qhd1440p(), FrameRate::rate30()));

    EXPECT_TRUE(uhd.isUnsupported());
    EXPECT_TRUE(qhd.isUnsupported());
}

TEST(VideoCapabilitiesTests, ReportsPixelBudgetOverflowAsUnsupported)
{
    const auto resolution = VideoResolution::fromDimensions(1920, 1200);
    ASSERT_TRUE(resolution);

    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();
    const auto assessment = capabilities.assess(
        format(resolution.value(), FrameRate::rate30()));

    EXPECT_TRUE(assessment.isUnsupported());
}

TEST(VideoCapabilitiesTests, ReportsHighFrameRatesAsUnsupported)
{
    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();
    const auto assessment = capabilities.assess(
        format(VideoResolution::fhd1080p(), FrameRate::rate120()));

    EXPECT_TRUE(assessment.isUnsupported());
}

TEST(VideoCapabilitiesTests, ReportsInterlacedAndPsfAsUnsupported)
{
    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();

    const auto interlaced = VideoScan::interlaced(
        FieldOrder::TopFieldFirst);
    ASSERT_TRUE(interlaced);

    const auto interlacedAssessment = capabilities.assess(
        format(VideoResolution::fhd1080p(), FrameRate::pal25(),
               interlaced.value()));
    const auto psfAssessment = capabilities.assess(
        format(VideoResolution::fhd1080p(), FrameRate::pal25(),
               VideoScan::psf()));

    EXPECT_TRUE(interlacedAssessment.isUnsupported());
    EXPECT_TRUE(psfAssessment.isUnsupported());
}

TEST(VideoCapabilitiesTests, ReportsNonSquarePixelsAndHdrAsUnsupported)
{
    const auto anamorphic = PixelAspectRatio::fromFraction(2, 1);
    ASSERT_TRUE(anamorphic);

    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();

    const auto nonSquare = capabilities.assess(
        format(VideoResolution::fhd1080p(), FrameRate::rate30(),
               VideoScan::progressive(), anamorphic.value()));
    const auto hdr = capabilities.assess(
        format(VideoResolution::fhd1080p(), FrameRate::rate30(),
               VideoScan::progressive(), PixelAspectRatio::squarePixels(),
               Colorimetry::Bt2100Pq));

    EXPECT_TRUE(nonSquare.isUnsupported());
    EXPECT_TRUE(hdr.isUnsupported());
}

TEST(VideoCapabilitiesTests, ReportsUnknownWhenCapabilitiesAreUnavailable)
{
    const VideoCapabilities capabilities = VideoCapabilities::unknown();
    const auto assessment =
        capabilities.assess(VideoFormat::defaultHd1080p30());

    EXPECT_FALSE(capabilities.isKnown());
    EXPECT_TRUE(assessment.isUnknown());
    EXPECT_EQ(assessment.status, CapabilityStatus::Unknown);
}

TEST(VideoCapabilitiesTests, ReportsInvalidFormatSeparately)
{
    const VideoCapabilities capabilities =
        VideoCapabilities::keymist01Defaults();
    const auto assessment = capabilities.assess(VideoFormat{});

    EXPECT_TRUE(assessment.isInvalid());
    EXPECT_EQ(assessment.status, CapabilityStatus::Invalid);
}

TEST(VideoCapabilitiesTests, HonorsCustomCapabilityLimits)
{
    const auto capabilities = VideoCapabilities::fromLimits(
        4096, std::int64_t{4096} * 2160, FrameRate::rate120(), true, true,
        true, true);
    ASSERT_TRUE(capabilities);

    const auto anamorphic = PixelAspectRatio::fromFraction(2, 1);
    ASSERT_TRUE(anamorphic);

    const auto interlaced = VideoScan::interlaced(
        FieldOrder::BottomFieldFirst);
    ASSERT_TRUE(interlaced);

    const auto uhdHdr = capabilities.value().assess(format(
        VideoResolution::uhd2160p(), FrameRate::rate120(),
        VideoScan::progressive(), anamorphic.value(), Colorimetry::Bt2100Hlg));
    const auto interlacedAssessment = capabilities.value().assess(format(
        VideoResolution::fhd1080p(), FrameRate::pal25(), interlaced.value()));
    const auto psfAssessment = capabilities.value().assess(format(
        VideoResolution::fhd1080p(), FrameRate::pal25(), VideoScan::psf()));

    EXPECT_TRUE(uhdHdr.isSupported());
    EXPECT_TRUE(interlacedAssessment.isSupported());
    EXPECT_TRUE(psfAssessment.isSupported());
}

TEST(VideoCapabilitiesTests, RejectsInvalidCustomLimits)
{
    const auto zeroDimension = VideoCapabilities::fromLimits(
        0, 100, FrameRate::rate30(), false, false, false, false);
    const auto zeroPixels = VideoCapabilities::fromLimits(
        1920, 0, FrameRate::rate30(), false, false, false, false);
    const auto invalidRate = VideoCapabilities::fromLimits(
        1920, 2073600, FrameRate{}, false, false, false, false);

    ASSERT_FALSE(zeroDimension);
    EXPECT_EQ(zeroDimension.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(zeroPixels);
    EXPECT_EQ(zeroPixels.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(invalidRate);
    EXPECT_EQ(invalidRate.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoCapabilitiesTests, ProvidesStableStatusLabels)
{
    EXPECT_EQ(keymist::core::video::toString(CapabilityStatus::Invalid),
              "Invalid");
    EXPECT_EQ(keymist::core::video::toString(CapabilityStatus::Supported),
              "Supported");
    EXPECT_EQ(keymist::core::video::toString(CapabilityStatus::Unsupported),
              "Unsupported");
    EXPECT_EQ(keymist::core::video::toString(CapabilityStatus::Unknown),
              "Unknown");
}

} // namespace
