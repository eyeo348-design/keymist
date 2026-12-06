#include "keymist/core/video/SequenceConfig.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/video/AspectRatio.h"
#include "keymist/core/video/ScanMode.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/core/video/VideoResolution.h"
#include "keymist/core/video/VideoStandards.h"

#include <gtest/gtest.h>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::FrameRate;
using keymist::core::video::Colorimetry;
using keymist::core::video::compareSourceToSequence;
using keymist::core::video::FrameRateConversionStrategy;
using keymist::core::video::FrameRateMode;
using keymist::core::video::FrameRateRelationship;
using keymist::core::video::PixelAspectRatio;
using keymist::core::video::SequenceConfig;
using keymist::core::video::SourceCompatibility;
using keymist::core::video::SourceVideoInfo;
using keymist::core::video::VideoFormat;
using keymist::core::video::VideoResolution;
using keymist::core::video::VideoScan;

SourceVideoInfo source(FrameRate rate, FrameRateMode mode,
                       VideoResolution resolution,
                       PixelAspectRatio pixelAspectRatio =
                           PixelAspectRatio::squarePixels(),
                       Colorimetry colorimetry = Colorimetry::Bt709)
{
    const auto format = VideoFormat::create(
        resolution, rate, VideoScan::progressive(), pixelAspectRatio,
        colorimetry);
    EXPECT_TRUE(format);

    const auto info = SourceVideoInfo::create(
        format.valueOr(VideoFormat{}), mode);
    EXPECT_TRUE(info);
    return info.valueOr(SourceVideoInfo{});
}

TEST(SequenceConfigTests, DefaultsToInvalidConfiguration)
{
    const SequenceConfig config;

    EXPECT_FALSE(config.isValid());
    EXPECT_FALSE(config.format().isValid());
}

TEST(SequenceConfigTests, ProvidesDefaultFullHdThirtyConfiguration)
{
    const SequenceConfig config = SequenceConfig::defaultConfig();

    ASSERT_TRUE(config.isValid());
    EXPECT_EQ(config.format().resolution(), VideoResolution::fhd1080p());
    EXPECT_EQ(config.format().frameRate(), FrameRate::rate30());
    EXPECT_TRUE(config.format().scan().isProgressive());
    EXPECT_TRUE(config.format().pixelAspectRatio().isSquare());
    EXPECT_EQ(config.format().colorimetry(), Colorimetry::Bt709);
}

TEST(SequenceConfigTests, CreatesFromValidatedFormat)
{
    const auto created = SequenceConfig::create(VideoFormat::defaultHd1080p30());

    ASSERT_TRUE(created);
    EXPECT_EQ(created.value(), SequenceConfig::defaultConfig());
}

TEST(SequenceConfigTests, CreatesFromParts)
{
    const auto created = SequenceConfig::create(
        VideoResolution::qhd1440p(), FrameRate::pal50(),
        VideoScan::progressive());

    ASSERT_TRUE(created);
    EXPECT_TRUE(created.value().isValid());
    EXPECT_EQ(created.value().format().resolution(),
              VideoResolution::qhd1440p());
    EXPECT_EQ(created.value().format().frameRate(), FrameRate::pal50());
}

TEST(SequenceConfigTests, CreatesFromBuiltInProfile)
{
    const auto created =
        SequenceConfig::fromProfile("hd_1080p_30_bt709");

    ASSERT_TRUE(created);
    EXPECT_EQ(created.value(), SequenceConfig::defaultConfig());
}

TEST(SequenceConfigTests, RejectsUnknownProfile)
{
    const auto created = SequenceConfig::fromProfile("not_a_profile");

    ASSERT_FALSE(created);
    EXPECT_EQ(created.error().code(), ErrorCode::InvalidArgument);
}

TEST(SequenceConfigTests, RejectsInvalidFormat)
{
    const auto created = SequenceConfig::create(VideoFormat{});

    ASSERT_FALSE(created);
    EXPECT_EQ(created.error().code(), ErrorCode::InvalidArgument);
}

TEST(SequenceConfigTests, AcceptsValidCustomConfigurationIndependentlyOfCapability)
{
    const auto created = SequenceConfig::create(
        VideoResolution::qhd1440p(), FrameRate::pal50(),
        VideoScan::progressive(), PixelAspectRatio::squarePixels(),
        Colorimetry::Bt709);

    ASSERT_TRUE(created);
    EXPECT_TRUE(created.value().isValid());
    EXPECT_EQ(created.value().format().resolution().width(), 2560);
    EXPECT_EQ(created.value().format().resolution().height(), 1440);
}

TEST(SequenceConfigTests, ReplacesFormatOnlyThroughExplicitCall)
{
    const SequenceConfig original = SequenceConfig::defaultConfig();

    const auto replaced = original.withFormat(
        VideoFormat::create(VideoResolution::hd720p(), FrameRate::rate60(),
                            VideoScan::progressive())
            .value());
    ASSERT_TRUE(replaced);
    EXPECT_EQ(replaced.value().format().resolution(),
              VideoResolution::hd720p());
    EXPECT_EQ(original.format().resolution(), VideoResolution::fhd1080p());

    const auto invalid = original.withFormat(VideoFormat{});
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code(), ErrorCode::InvalidArgument);
}

TEST(SourceCompatibilityTests, MatchesConstantSourceExactly)
{
    const SequenceConfig sequence = SequenceConfig::defaultConfig();
    const SourceVideoInfo matching = source(
        FrameRate::rate30(), FrameRateMode::Constant,
        VideoResolution::fhd1080p());
    const SourceVideoInfo differentRate = source(
        FrameRate::film24(), FrameRateMode::Constant,
        VideoResolution::fhd1080p());

    const SourceCompatibility match =
        compareSourceToSequence(sequence, matching);
    const SourceCompatibility rateMismatch =
        compareSourceToSequence(sequence, differentRate);

    EXPECT_EQ(match.frameRate, FrameRateRelationship::Match);
    EXPECT_TRUE(match.resolutionMatches);
    EXPECT_TRUE(match.pixelAspectRatioMatches);
    EXPECT_TRUE(match.colorimetryMatches);

    EXPECT_EQ(rateMismatch.frameRate, FrameRateRelationship::Mismatch);
    EXPECT_TRUE(rateMismatch.resolutionMatches);
}

TEST(SourceCompatibilityTests, ReportsResolutionPixelAndColorimetryMismatches)
{
    const SequenceConfig sequence = SequenceConfig::defaultConfig();
    const auto anamorphic = PixelAspectRatio::fromFraction(2, 1);
    ASSERT_TRUE(anamorphic);

    const SourceVideoInfo sourceInfo = source(
        FrameRate::rate30(), FrameRateMode::Constant,
        VideoResolution::hd720p(), anamorphic.value(),
        Colorimetry::Bt2020);

    const SourceCompatibility compatibility =
        compareSourceToSequence(sequence, sourceInfo);

    EXPECT_EQ(compatibility.frameRate, FrameRateRelationship::Match);
    EXPECT_FALSE(compatibility.resolutionMatches);
    EXPECT_FALSE(compatibility.pixelAspectRatioMatches);
    EXPECT_FALSE(compatibility.colorimetryMatches);
}

TEST(SourceCompatibilityTests, TreatsVariableFrameRateAsUnknown)
{
    const SequenceConfig sequence = SequenceConfig::defaultConfig();
    const SourceVideoInfo variable = source(
        FrameRate::film24(), FrameRateMode::Variable,
        VideoResolution::fhd1080p());

    const SourceCompatibility compatibility =
        compareSourceToSequence(sequence, variable);

    EXPECT_EQ(compatibility.frameRate, FrameRateRelationship::Unknown);
    EXPECT_TRUE(compatibility.resolutionMatches);
}

TEST(SourceCompatibilityTests, TreatsUnknownFrameRateModeAsUnknown)
{
    const SequenceConfig sequence = SequenceConfig::defaultConfig();
    const SourceVideoInfo unknown = source(
        FrameRate::rate30(), FrameRateMode::Unknown,
        VideoResolution::fhd1080p());

    const SourceCompatibility compatibility =
        compareSourceToSequence(sequence, unknown);

    EXPECT_EQ(compatibility.frameRate, FrameRateRelationship::Unknown);
}

TEST(SourceCompatibilityTests, InvalidInputsProduceUnknownRelationship)
{
    const SourceCompatibility compatibility =
        compareSourceToSequence(SequenceConfig{}, SourceVideoInfo{});

    EXPECT_EQ(compatibility.frameRate, FrameRateRelationship::Unknown);
    EXPECT_FALSE(compatibility.resolutionMatches);
    EXPECT_FALSE(compatibility.pixelAspectRatioMatches);
    EXPECT_FALSE(compatibility.colorimetryMatches);
}

TEST(SequenceConfigTests, ProvidesStableRelationshipAndStrategyLabels)
{
    EXPECT_EQ(keymist::core::video::toString(FrameRateRelationship::Match),
              "Match");
    EXPECT_EQ(keymist::core::video::toString(FrameRateRelationship::Mismatch),
              "Mismatch");
    EXPECT_EQ(keymist::core::video::toString(FrameRateRelationship::Unknown),
              "Unknown");
    EXPECT_EQ(keymist::core::video::toString(
                  FrameRateConversionStrategy::MotionCompensated),
              "MotionCompensated");
}

} // namespace
