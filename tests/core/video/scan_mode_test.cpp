#include "keymist/core/video/ScanMode.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/types/Rational.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::FrameRate;
using keymist::core::types::Rational;
using keymist::core::video::FieldOrder;
using keymist::core::video::ScanMode;
using keymist::core::video::VideoScan;

VideoScan interlaced(FieldOrder order)
{
    const auto result = VideoScan::interlaced(order);
    EXPECT_TRUE(result);
    return result.valueOr(VideoScan{});
}

TEST(ScanModeTests, DefaultsToProgressive)
{
    const VideoScan scan;

    EXPECT_TRUE(scan.isValid());
    EXPECT_TRUE(scan.isProgressive());
    EXPECT_FALSE(scan.isInterlaced());
    EXPECT_FALSE(scan.isPsf());
    EXPECT_EQ(scan.fieldOrder(), FieldOrder::NotApplicable);
}

TEST(ScanModeTests, CreatesProgressive)
{
    const auto scan = VideoScan::create(ScanMode::Progressive,
                                        FieldOrder::NotApplicable);

    ASSERT_TRUE(scan);
    EXPECT_TRUE(scan.value().isProgressive());
    EXPECT_EQ(scan.value(), VideoScan::progressive());
}

TEST(ScanModeTests, CreatesInterlacedFieldOrders)
{
    const VideoScan top = interlaced(FieldOrder::TopFieldFirst);
    const VideoScan bottom = interlaced(FieldOrder::BottomFieldFirst);

    EXPECT_TRUE(top.isInterlaced());
    EXPECT_EQ(top.fieldOrder(), FieldOrder::TopFieldFirst);
    EXPECT_TRUE(bottom.isInterlaced());
    EXPECT_EQ(bottom.fieldOrder(), FieldOrder::BottomFieldFirst);
    EXPECT_NE(top, bottom);
}

TEST(ScanModeTests, CreatesProgressiveSegmentedFrame)
{
    const VideoScan scan = VideoScan::psf();

    EXPECT_TRUE(scan.isValid());
    EXPECT_TRUE(scan.isPsf());
    EXPECT_FALSE(scan.isProgressive());
    EXPECT_FALSE(scan.isInterlaced());
    EXPECT_EQ(scan.fieldOrder(), FieldOrder::NotApplicable);
}

TEST(ScanModeTests, RejectsInvalidModeAndFieldOrderCombinations)
{
    const auto progressiveWithFields = VideoScan::create(
        ScanMode::Progressive, FieldOrder::TopFieldFirst);
    const auto interlacedWithoutFields = VideoScan::create(
        ScanMode::Interlaced, FieldOrder::NotApplicable);
    const auto psfWithFields = VideoScan::create(ScanMode::Psf,
                                                 FieldOrder::BottomFieldFirst);

    ASSERT_FALSE(progressiveWithFields);
    EXPECT_EQ(progressiveWithFields.error().code(),
              ErrorCode::InvalidArgument);
    ASSERT_FALSE(interlacedWithoutFields);
    EXPECT_EQ(interlacedWithoutFields.error().code(),
              ErrorCode::InvalidArgument);
    ASSERT_FALSE(psfWithFields);
    EXPECT_EQ(psfWithFields.error().code(), ErrorCode::InvalidArgument);
}

TEST(ScanModeTests, RejectsUnknownEnumValues)
{
    const auto unknownMode = VideoScan::create(static_cast<ScanMode>(99),
                                               FieldOrder::NotApplicable);
    const auto unknownOrder = VideoScan::create(
        ScanMode::Progressive, static_cast<FieldOrder>(99));

    ASSERT_FALSE(unknownMode);
    EXPECT_EQ(unknownMode.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(unknownOrder);
    EXPECT_EQ(unknownOrder.error().code(), ErrorCode::InvalidArgument);
}

TEST(ScanModeTests, FieldRateMatchesFrameRateForProgressiveAndPsf)
{
    const auto progressive =
        VideoScan::progressive().fieldRate(FrameRate::film24());
    const auto psf = VideoScan::psf().fieldRate(FrameRate::film24());

    ASSERT_TRUE(progressive);
    ASSERT_TRUE(psf);
    EXPECT_EQ(progressive.value(), Rational::fromInteger(24));
    EXPECT_EQ(psf.value(), Rational::fromInteger(24));
}

TEST(ScanModeTests, FieldRateDoublesForInterlaced)
{
    const VideoScan scan = interlaced(FieldOrder::TopFieldFirst);

    const auto pal = scan.fieldRate(FrameRate::pal25());
    const auto ntsc = scan.fieldRate(FrameRate::ntsc29_97());

    ASSERT_TRUE(pal);
    ASSERT_TRUE(ntsc);
    EXPECT_EQ(pal.value(), Rational::fromInteger(50));
    EXPECT_EQ(ntsc.value(), Rational::fromFraction(60000, 1001).value());
}

TEST(ScanModeTests, FieldRateReportsOverflow)
{
    const auto rate = FrameRate::fromFraction(
        std::numeric_limits<std::int32_t>::max(), 1);
    ASSERT_TRUE(rate);

    const auto fieldRate =
        interlaced(FieldOrder::TopFieldFirst).fieldRate(rate.value());

    ASSERT_FALSE(fieldRate);
    EXPECT_EQ(fieldRate.error().code(), ErrorCode::InvalidArgument);
}

TEST(ScanModeTests, FieldRateReducesBeforeRangeCheck)
{
    const auto rate = FrameRate::fromFraction(
        std::numeric_limits<std::int32_t>::max(), 2);
    ASSERT_TRUE(rate);

    const auto fieldRate =
        interlaced(FieldOrder::BottomFieldFirst).fieldRate(rate.value());

    ASSERT_TRUE(fieldRate);
    EXPECT_EQ(fieldRate.value(),
              keymist::core::types::Rational::fromInteger(
                  std::numeric_limits<std::int32_t>::max()));
}

TEST(ScanModeTests, FieldRateRejectsInvalidFrameRate)
{
    const auto fieldRate =
        VideoScan::progressive().fieldRate(FrameRate{});

    ASSERT_FALSE(fieldRate);
    EXPECT_EQ(fieldRate.error().code(), ErrorCode::InvalidArgument);
}

TEST(ScanModeTests, ProvidesStableLabels)
{
    EXPECT_EQ(keymist::core::video::toString(ScanMode::Progressive),
              "Progressive");
    EXPECT_EQ(keymist::core::video::toString(ScanMode::Interlaced),
              "Interlaced");
    EXPECT_EQ(keymist::core::video::toString(ScanMode::Psf), "Psf");
    EXPECT_EQ(keymist::core::video::toString(FieldOrder::NotApplicable),
              "NotApplicable");
    EXPECT_EQ(keymist::core::video::toString(FieldOrder::TopFieldFirst),
              "TopFieldFirst");
    EXPECT_EQ(keymist::core::video::toString(FieldOrder::BottomFieldFirst),
              "BottomFieldFirst");
}

} // namespace
