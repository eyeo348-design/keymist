#include "keymist/core/video/VideoResolution.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::video::VideoResolution;

VideoResolution resolution(std::int64_t width, std::int64_t height)
{
    const auto result = VideoResolution::fromDimensions(width, height);
    EXPECT_TRUE(result);
    return result.valueOr(VideoResolution{});
}

TEST(VideoResolutionTests, DefaultsToInvalidZeroResolution)
{
    const VideoResolution value;

    EXPECT_FALSE(value.isValid());
    EXPECT_EQ(value.width(), 0);
    EXPECT_EQ(value.height(), 0);
    EXPECT_EQ(value.pixelCount(), 0);
    EXPECT_FALSE(value.isLandscape());
    EXPECT_FALSE(value.isPortrait());
    EXPECT_FALSE(value.isSquare());
}

TEST(VideoResolutionTests, ProvidesCommonLandscapePresets)
{
    EXPECT_EQ(VideoResolution::sd640x360(), resolution(640, 360));
    EXPECT_EQ(VideoResolution::hd720p(), resolution(1280, 720));
    EXPECT_EQ(VideoResolution::fhd1080p(), resolution(1920, 1080));
    EXPECT_EQ(VideoResolution::qhd1440p(), resolution(2560, 1440));
    EXPECT_EQ(VideoResolution::uhd2160p(), resolution(3840, 2160));
    EXPECT_EQ(VideoResolution::dci2k(), resolution(2048, 1080));
}

TEST(VideoResolutionTests, ProvidesCommonPortraitAndSquarePresets)
{
    EXPECT_EQ(VideoResolution::portrait360x640(), resolution(360, 640));
    EXPECT_EQ(VideoResolution::portrait720x1280(), resolution(720, 1280));
    EXPECT_EQ(VideoResolution::portrait1080x1920(), resolution(1080, 1920));
    EXPECT_EQ(VideoResolution::square720(), resolution(720, 720));
    EXPECT_EQ(VideoResolution::square1080(), resolution(1080, 1080));
    EXPECT_EQ(VideoResolution::square1440(), resolution(1440, 1440));
}

TEST(VideoResolutionTests, AcceptsCustomDimensions)
{
    const VideoResolution value = resolution(1600, 900);

    EXPECT_TRUE(value.isValid());
    EXPECT_EQ(value.width(), 1600);
    EXPECT_EQ(value.height(), 900);
    EXPECT_EQ(value.pixelCount(), 1440000);
    EXPECT_TRUE(value.isLandscape());
}

TEST(VideoResolutionTests, RejectsZeroAndNegativeDimensions)
{
    const auto zeroWidth = VideoResolution::fromDimensions(0, 1080);
    const auto zeroHeight = VideoResolution::fromDimensions(1920, 0);
    const auto negativeWidth = VideoResolution::fromDimensions(-1920, 1080);
    const auto negativeHeight = VideoResolution::fromDimensions(1920, -1080);

    ASSERT_FALSE(zeroWidth);
    EXPECT_EQ(zeroWidth.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(zeroHeight);
    EXPECT_EQ(zeroHeight.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negativeWidth);
    EXPECT_EQ(negativeWidth.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(negativeHeight);
    EXPECT_EQ(negativeHeight.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoResolutionTests, RejectsDimensionsOutside32BitRange)
{
    constexpr std::int64_t kTooLarge =
        static_cast<std::int64_t>(std::numeric_limits<std::int32_t>::max()) + 1;

    const auto widthTooLarge = VideoResolution::fromDimensions(kTooLarge, 1);
    const auto heightTooLarge = VideoResolution::fromDimensions(1, kTooLarge);
    const auto enormous =
        VideoResolution::fromDimensions(std::numeric_limits<std::int64_t>::max(),
                                        2);

    ASSERT_FALSE(widthTooLarge);
    EXPECT_EQ(widthTooLarge.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(heightTooLarge);
    EXPECT_EQ(heightTooLarge.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(enormous);
    EXPECT_EQ(enormous.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoResolutionTests, ComputesPixelCountWithoutOverflow)
{
    constexpr std::int64_t kMax =
        std::numeric_limits<std::int32_t>::max();

    const VideoResolution value = resolution(kMax, kMax);

    EXPECT_TRUE(value.isValid());
    EXPECT_EQ(value.pixelCount(), kMax * kMax);
}

TEST(VideoResolutionTests, DetectsOrientation)
{
    EXPECT_TRUE(VideoResolution::fhd1080p().isLandscape());
    EXPECT_FALSE(VideoResolution::fhd1080p().isPortrait());
    EXPECT_FALSE(VideoResolution::fhd1080p().isSquare());

    EXPECT_TRUE(VideoResolution::portrait1080x1920().isPortrait());
    EXPECT_FALSE(VideoResolution::portrait1080x1920().isLandscape());
    EXPECT_FALSE(VideoResolution::portrait1080x1920().isSquare());

    EXPECT_TRUE(VideoResolution::square1080().isSquare());
    EXPECT_FALSE(VideoResolution::square1080().isLandscape());
    EXPECT_FALSE(VideoResolution::square1080().isPortrait());
}

TEST(VideoResolutionTests, OrdersByDimensions)
{
    EXPECT_LT(VideoResolution::sd640x360(), VideoResolution::hd720p());
    EXPECT_LT(VideoResolution::hd720p(), VideoResolution::fhd1080p());
    EXPECT_LT(VideoResolution::fhd1080p(), VideoResolution::qhd1440p());
    EXPECT_LT(VideoResolution::qhd1440p(), VideoResolution::uhd2160p());
}

} // namespace
