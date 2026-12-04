#include "keymist/core/time/TimeConversion.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/time/SampleRate.h"
#include "keymist/core/time/Timebase.h"
#include "keymist/core/types/Rational.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::convert;
using keymist::core::time::convertTicks;
using keymist::core::time::frameIndexToProjectTime;
using keymist::core::time::frameIndexToTimestamp;
using keymist::core::time::frameRange;
using keymist::core::time::FrameRate;
using keymist::core::time::fromProjectTime;
using keymist::core::time::isFrameAligned;
using keymist::core::time::isProjectTimeFrameAligned;
using keymist::core::time::projectTimeToFrameIndex;
using keymist::core::time::projectTimeToSampleIndex;
using keymist::core::time::RoundingPolicy;
using keymist::core::time::sampleIndexToProjectTime;
using keymist::core::time::sampleIndexToTimestamp;
using keymist::core::time::SampleRate;
using keymist::core::time::Timebase;
using keymist::core::time::Timestamp;
using keymist::core::time::timestampToFrameIndex;
using keymist::core::time::timestampToSampleIndex;
using keymist::core::time::toProjectTime;
using keymist::core::types::Rational;
using keymist::core::types::TimeValue;

Timebase timebase(std::int32_t numerator, std::int32_t denominator)
{
    const auto rational = Rational::fromFraction(numerator, denominator);
    EXPECT_TRUE(rational);

    const auto result =
        Timebase::fromSecondsPerTick(rational.valueOr(Rational{}));
    EXPECT_TRUE(result);
    return result.valueOr(Timebase{});
}

Timestamp timestamp(std::int64_t ticks, Timebase source)
{
    const auto result = Timestamp::fromTicks(ticks, source);
    EXPECT_TRUE(result);
    return result.valueOr(Timestamp{});
}

TimeValue projectTicks(std::int64_t ticks)
{
    return TimeValue::fromTicks(ticks);
}

std::int64_t requireTicks(
    keymist::core::errors::Result<std::int64_t> result)
{
    EXPECT_TRUE(result);
    return result.valueOr(0);
}

bool frameAligned(const Timestamp &value, const FrameRate &rate)
{
    const auto result = isFrameAligned(value, rate);
    EXPECT_TRUE(result);
    return result.valueOr(false);
}

bool projectFrameAligned(TimeValue value, const FrameRate &rate)
{
    const auto result = isProjectTimeFrameAligned(value, rate);
    EXPECT_TRUE(result);
    return result.valueOr(false);
}

TEST(TimeConversionTests, ConvertsExactlyBetweenWholeSecondTimebases)
{
    const Timebase seconds = Timebase::seconds();
    const Timebase milliseconds = Timebase::milliseconds();

    EXPECT_EQ(requireTicks(convertTicks(2, seconds, milliseconds,
                                        RoundingPolicy::Exact)),
              std::int64_t{2000});
    EXPECT_EQ(requireTicks(convertTicks(2000, milliseconds, seconds,
                                        RoundingPolicy::Exact)),
              std::int64_t{2});
    EXPECT_EQ(requireTicks(convertTicks(-2000, milliseconds, seconds,
                                        RoundingPolicy::Exact)),
              std::int64_t{-2});
    EXPECT_EQ(requireTicks(convertTicks(0, seconds, milliseconds,
                                        RoundingPolicy::Exact)),
              std::int64_t{0});
}

TEST(TimeConversionTests, ConvertsExactlyBetweenProjectAndFrameTimebases)
{
    const Timebase project = Timebase::project();
    const auto ntsc = FrameRate::ntsc29_97().frameDuration();
    const auto ntsc59 = FrameRate::ntsc59_94().frameDuration();
    const auto pal = FrameRate::pal25().frameDuration();

    ASSERT_TRUE(ntsc);
    ASSERT_TRUE(ntsc59);
    ASSERT_TRUE(pal);

    EXPECT_EQ(requireTicks(convertTicks(1, ntsc.value(), project,
                                        RoundingPolicy::Exact)),
              std::int64_t{8008});
    EXPECT_EQ(requireTicks(convertTicks(8008, project, ntsc.value(),
                                        RoundingPolicy::Exact)),
              std::int64_t{1});
    EXPECT_EQ(requireTicks(convertTicks(1, ntsc59.value(), project,
                                        RoundingPolicy::Exact)),
              std::int64_t{4004});
    EXPECT_EQ(requireTicks(convertTicks(1, pal.value(), project,
                                        RoundingPolicy::Exact)),
              std::int64_t{9600});
}

TEST(TimeConversionTests, ConvertsLargeFrameCountsExactly)
{
    const auto ntsc = FrameRate::ntsc29_97().frameDuration();
    ASSERT_TRUE(ntsc);

    EXPECT_EQ(requireTicks(convertTicks(1000000, ntsc.value(),
                                        Timebase::project(),
                                        RoundingPolicy::Exact)),
              std::int64_t{8008000000});
}

TEST(TimeConversionTests, HandlesWideIntermediateProducts)
{
    // The multiplication exceeds 64 bits before division, but the quotient
    // fits. This exercises the portable 128-bit intermediate path.
    const Timebase wide = timebase(3, 2000000000);

    const auto result = convertTicks(12000000001LL, Timebase::seconds(), wide,
                                     RoundingPolicy::TowardZero);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value(), std::int64_t{8000000000666666666});
}

TEST(TimeConversionTests, AppliesRoundingPoliciesToPositiveInexactValues)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timebase third = timebase(1, 3);

    // One millisecond is 3/1000 of a one-third-second tick.
    EXPECT_EQ(requireTicks(convertTicks(1, milliseconds, third,
                                        RoundingPolicy::TowardZero)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(convertTicks(1, milliseconds, third,
                                        RoundingPolicy::Floor)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(convertTicks(1, milliseconds, third,
                                        RoundingPolicy::Ceiling)),
              std::int64_t{1});
    EXPECT_EQ(requireTicks(convertTicks(1, milliseconds, third,
                                        RoundingPolicy::Nearest)),
              std::int64_t{0});

    const auto exact = convertTicks(1, milliseconds, third,
                                    RoundingPolicy::Exact);
    ASSERT_FALSE(exact);
    EXPECT_EQ(exact.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimeConversionTests, AppliesRoundingPoliciesToNegativeInexactValues)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timebase third = timebase(1, 3);

    // One negative millisecond is -3/1000 of a one-third-second tick.
    EXPECT_EQ(requireTicks(convertTicks(-1, milliseconds, third,
                                        RoundingPolicy::TowardZero)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(convertTicks(-1, milliseconds, third,
                                        RoundingPolicy::Floor)),
              std::int64_t{-1});
    EXPECT_EQ(requireTicks(convertTicks(-1, milliseconds, third,
                                        RoundingPolicy::Ceiling)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(convertTicks(-1, milliseconds, third,
                                        RoundingPolicy::Nearest)),
              std::int64_t{0});

    EXPECT_FALSE(convertTicks(-1, milliseconds, third,
                              RoundingPolicy::Exact));
}

TEST(TimeConversionTests, RoundsNearestHalfAwayFromZero)
{
    const Timebase half = timebase(1, 2);
    const Timebase seconds = Timebase::seconds();
    const Timebase third = timebase(1, 3);

    // Half a tick rounds away from zero in both directions.
    EXPECT_EQ(requireTicks(convertTicks(1, half, seconds,
                                        RoundingPolicy::Nearest)),
              std::int64_t{1});
    EXPECT_EQ(requireTicks(convertTicks(-1, half, seconds,
                                        RoundingPolicy::Nearest)),
              std::int64_t{-1});

    // One third of a tick is below the half-way point.
    EXPECT_EQ(requireTicks(convertTicks(1, third, seconds,
                                        RoundingPolicy::Nearest)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(convertTicks(-1, third, seconds,
                                        RoundingPolicy::Nearest)),
              std::int64_t{0});
}

TEST(TimeConversionTests, ConvertsTimestampsAndCarriesDestinationTimebase)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timebase project = Timebase::project();

    const auto rounded = convert(timestamp(1500, milliseconds),
                                 Timebase::seconds(),
                                 RoundingPolicy::Nearest);

    ASSERT_TRUE(rounded);
    EXPECT_EQ(rounded.value().ticks(), std::int64_t{2});
    EXPECT_EQ(rounded.value().timebase(), Timebase::seconds());

    const auto exact = convert(timestamp(1, milliseconds), project,
                               RoundingPolicy::Exact);

    ASSERT_TRUE(exact);
    EXPECT_EQ(exact.value().ticks(), std::int64_t{240});
    EXPECT_EQ(exact.value().timebase(), project);

    const auto negative = convert(timestamp(-1, milliseconds), project,
                                  RoundingPolicy::Exact);

    ASSERT_TRUE(negative);
    EXPECT_EQ(negative.value().ticks(), std::int64_t{-240});
}

TEST(TimeConversionTests, BridgesToAndFromProjectTime)
{
    const Timebase milliseconds = Timebase::milliseconds();
    const Timebase project = Timebase::project();

    const auto toProject = toProjectTime(timestamp(1, milliseconds),
                                         RoundingPolicy::Exact);

    ASSERT_TRUE(toProject);
    EXPECT_EQ(toProject.value(), projectTicks(240));

    const auto fromProject =
        fromProjectTime(projectTicks(240), milliseconds, RoundingPolicy::Exact);

    ASSERT_TRUE(fromProject);
    EXPECT_EQ(fromProject.value().ticks(), std::int64_t{1});
    EXPECT_EQ(fromProject.value().timebase(), milliseconds);

    EXPECT_FALSE(toProjectTime(Timestamp{}, RoundingPolicy::Exact));
    EXPECT_FALSE(fromProjectTime(projectTicks(1), Timebase{},
                                 RoundingPolicy::Exact));
}

TEST(TimeConversionTests, ConvertsZeroBasedFrameIndices)
{
    const auto zero = frameIndexToProjectTime(0, FrameRate::film24(),
                                              RoundingPolicy::Exact);
    const auto one = frameIndexToProjectTime(1, FrameRate::film24(),
                                             RoundingPolicy::Exact);
    const auto two = frameIndexToProjectTime(2, FrameRate::film24(),
                                             RoundingPolicy::Exact);
    const auto negative = frameIndexToProjectTime(-1, FrameRate::film24(),
                                                  RoundingPolicy::Exact);

    ASSERT_TRUE(zero);
    ASSERT_TRUE(one);
    ASSERT_TRUE(two);
    ASSERT_TRUE(negative);

    EXPECT_EQ(zero.value(), projectTicks(0));
    EXPECT_EQ(one.value(), projectTicks(10000));
    EXPECT_EQ(two.value(), projectTicks(20000));
    EXPECT_EQ(negative.value(), projectTicks(-10000));
}

TEST(TimeConversionTests, ConvertsFractionalFrameRatesExactly)
{
    const auto film23 = frameIndexToProjectTime(1, FrameRate::film23_976(),
                                                RoundingPolicy::Exact);
    const auto ntsc29 = frameIndexToProjectTime(1, FrameRate::ntsc29_97(),
                                                RoundingPolicy::Exact);
    const auto ntsc59 = frameIndexToProjectTime(1, FrameRate::ntsc59_94(),
                                                RoundingPolicy::Exact);

    ASSERT_TRUE(film23);
    ASSERT_TRUE(ntsc29);
    ASSERT_TRUE(ntsc59);

    EXPECT_EQ(film23.value(), projectTicks(10010));
    EXPECT_EQ(ntsc29.value(), projectTicks(8008));
    EXPECT_EQ(ntsc59.value(), projectTicks(4004));
}

TEST(TimeConversionTests, ConvertsProjectTimeToFrameIndexWithRounding)
{
    const FrameRate ntsc = FrameRate::ntsc29_97();
    const TimeValue justBefore = projectTicks(8007);
    const TimeValue boundary = projectTicks(8008);
    const TimeValue negativeJustBefore = projectTicks(-8007);

    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  justBefore, ntsc, RoundingPolicy::TowardZero)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  justBefore, ntsc, RoundingPolicy::Floor)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  justBefore, ntsc, RoundingPolicy::Ceiling)),
              std::int64_t{1});
    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  justBefore, ntsc, RoundingPolicy::Nearest)),
              std::int64_t{1});
    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  boundary, ntsc, RoundingPolicy::Exact)),
              std::int64_t{1});
    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  negativeJustBefore, ntsc, RoundingPolicy::TowardZero)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  negativeJustBefore, ntsc, RoundingPolicy::Floor)),
              std::int64_t{-1});
    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  negativeJustBefore, ntsc, RoundingPolicy::Ceiling)),
              std::int64_t{0});
    EXPECT_EQ(requireTicks(projectTimeToFrameIndex(
                  negativeJustBefore, ntsc, RoundingPolicy::Nearest)),
              std::int64_t{-1});

    EXPECT_FALSE(projectTimeToFrameIndex(justBefore, ntsc,
                                         RoundingPolicy::Exact));
}

TEST(TimeConversionTests, ChecksFrameAlignment)
{
    const auto ntsc = FrameRate::ntsc29_97().frameDuration();
    ASSERT_TRUE(ntsc);

    EXPECT_TRUE(frameAligned(timestamp(8008, Timebase::project()),
                             FrameRate::ntsc29_97()));
    EXPECT_FALSE(frameAligned(timestamp(8007, Timebase::project()),
                              FrameRate::ntsc29_97()));
    EXPECT_TRUE(frameAligned(timestamp(1, ntsc.value()),
                             FrameRate::ntsc29_97()));
    EXPECT_FALSE(frameAligned(timestamp(1, Timebase::milliseconds()),
                              FrameRate::ntsc29_97()));
    EXPECT_TRUE(projectFrameAligned(projectTicks(10000),
                                    FrameRate::film24()));
    EXPECT_FALSE(projectFrameAligned(projectTicks(9999),
                                     FrameRate::film24()));
    EXPECT_TRUE(projectFrameAligned(projectTicks(-10000),
                                    FrameRate::film24()));
    EXPECT_FALSE(projectFrameAligned(projectTicks(-9999),
                                     FrameRate::film24()));
    EXPECT_FALSE(isFrameAligned(Timestamp{}, FrameRate::film24()));
}

TEST(TimeConversionTests, BuildsHalfOpenFrameRanges)
{
    const auto first = frameRange(0, 3, FrameRate::pal25());
    const auto adjacent = frameRange(3, 1, FrameRate::pal25());
    const auto ntsc = frameRange(2, 2, FrameRate::ntsc29_97());
    const auto empty = frameRange(5, 0, FrameRate::pal25());

    ASSERT_TRUE(first);
    ASSERT_TRUE(adjacent);
    ASSERT_TRUE(ntsc);
    ASSERT_TRUE(empty);

    EXPECT_EQ(first.value().start(), projectTicks(0));
    EXPECT_EQ(first.value().end(), projectTicks(28800));
    EXPECT_EQ(first.value().duration(), projectTicks(28800));
    EXPECT_TRUE(first.value().contains(projectTicks(0)));
    EXPECT_TRUE(first.value().contains(projectTicks(28799)));
    EXPECT_FALSE(first.value().contains(projectTicks(28800)));

    EXPECT_EQ(adjacent.value().start(), projectTicks(28800));
    EXPECT_FALSE(first.value().overlaps(adjacent.value()));

    EXPECT_EQ(ntsc.value().start(), projectTicks(16016));
    EXPECT_EQ(ntsc.value().end(), projectTicks(32032));

    EXPECT_TRUE(empty.value().isEmpty());
    EXPECT_EQ(empty.value().start(), projectTicks(48000));
    EXPECT_EQ(empty.value().end(), projectTicks(48000));
}

TEST(TimeConversionTests, RejectsInvalidFrameRanges)
{
    const auto negativeCount = frameRange(0, -1, FrameRate::pal25());
    const auto notRepresentable = frameRange(
        0, 1, FrameRate::fromFraction(7, 3).valueOr(FrameRate{}));
    const auto overflow = frameRange(std::numeric_limits<std::int64_t>::max(),
                                     1, FrameRate::pal25());

    ASSERT_FALSE(negativeCount);
    EXPECT_EQ(negativeCount.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(notRepresentable);
    EXPECT_EQ(notRepresentable.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(overflow);
    EXPECT_EQ(overflow.error().code(), ErrorCode::InvalidArgument);
}

TEST(TimeConversionTests, ConvertsSampleIndicesToProjectTime)
{
    const SampleRate rate48000 = SampleRate::hz48000();
    const SampleRate rate96000 = SampleRate::hz96000();

    EXPECT_EQ(frameIndexToProjectTime(0, FrameRate::film24(),
                                      RoundingPolicy::Exact)
                  .valueOr(TimeValue{}),
              projectTicks(0));

    EXPECT_EQ(sampleIndexToProjectTime(0, rate48000, RoundingPolicy::Exact)
                  .valueOr(TimeValue{}),
              projectTicks(0));
    EXPECT_EQ(sampleIndexToProjectTime(1, rate48000, RoundingPolicy::Exact)
                  .valueOr(TimeValue{}),
              projectTicks(5));
    EXPECT_EQ(sampleIndexToProjectTime(10, rate48000, RoundingPolicy::Exact)
                  .valueOr(TimeValue{}),
              projectTicks(50));
    EXPECT_EQ(sampleIndexToProjectTime(-1, rate48000, RoundingPolicy::Exact)
                  .valueOr(TimeValue{}),
              projectTicks(-5));

    // 96000 Hz gives 2.5 project ticks per sample; exact half ticks round away
    // from zero under Nearest.
    EXPECT_EQ(sampleIndexToProjectTime(1, rate96000,
                                       RoundingPolicy::Nearest)
                  .valueOr(TimeValue{}),
              projectTicks(3));
    EXPECT_EQ(sampleIndexToProjectTime(1, rate96000,
                                       RoundingPolicy::TowardZero)
                  .valueOr(TimeValue{}),
              projectTicks(2));
    EXPECT_EQ(sampleIndexToProjectTime(1, rate96000, RoundingPolicy::Floor)
                  .valueOr(TimeValue{}),
              projectTicks(2));
    EXPECT_EQ(sampleIndexToProjectTime(1, rate96000, RoundingPolicy::Ceiling)
                  .valueOr(TimeValue{}),
              projectTicks(3));
    EXPECT_EQ(sampleIndexToProjectTime(-1, rate96000,
                                       RoundingPolicy::Nearest)
                  .valueOr(TimeValue{}),
              projectTicks(-3));

    EXPECT_FALSE(sampleIndexToProjectTime(1, rate96000,
                                          RoundingPolicy::Exact));
}

TEST(TimeConversionTests, RoundsInexactSampleRatesInProjectTime)
{
    const SampleRate rate44100 = SampleRate::hz44100();
    const SampleRate rate88200 = SampleRate::hz88200();

    // 44100 Hz is 800/147 project ticks per sample.
    EXPECT_EQ(sampleIndexToProjectTime(1, rate44100, RoundingPolicy::Floor)
                  .valueOr(TimeValue{}),
              projectTicks(5));
    EXPECT_EQ(sampleIndexToProjectTime(1, rate44100, RoundingPolicy::Ceiling)
                  .valueOr(TimeValue{}),
              projectTicks(6));
    EXPECT_EQ(sampleIndexToProjectTime(1, rate44100, RoundingPolicy::Nearest)
                  .valueOr(TimeValue{}),
              projectTicks(5));
    EXPECT_EQ(sampleIndexToProjectTime(2, rate44100, RoundingPolicy::Nearest)
                  .valueOr(TimeValue{}),
              projectTicks(11));
    EXPECT_FALSE(sampleIndexToProjectTime(1, rate44100,
                                          RoundingPolicy::Exact));

    // 88200 Hz is 400/147 project ticks per sample.
    EXPECT_EQ(sampleIndexToProjectTime(1, rate88200, RoundingPolicy::Floor)
                  .valueOr(TimeValue{}),
              projectTicks(2));
    EXPECT_EQ(sampleIndexToProjectTime(1, rate88200, RoundingPolicy::Ceiling)
                  .valueOr(TimeValue{}),
              projectTicks(3));
    EXPECT_EQ(sampleIndexToProjectTime(1, rate88200, RoundingPolicy::Nearest)
                  .valueOr(TimeValue{}),
              projectTicks(3));
    EXPECT_FALSE(sampleIndexToProjectTime(1, rate88200,
                                          RoundingPolicy::Exact));
}

TEST(TimeConversionTests, ConvertsProjectTimeToSampleIndex)
{
    const SampleRate rate48000 = SampleRate::hz48000();
    const SampleRate rate96000 = SampleRate::hz96000();

    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(5), rate48000, RoundingPolicy::Exact)),
              std::int64_t{1});
    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(10), rate48000, RoundingPolicy::Exact)),
              std::int64_t{2});
    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(6), rate48000, RoundingPolicy::Nearest)),
              std::int64_t{1});
    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(8), rate48000, RoundingPolicy::Nearest)),
              std::int64_t{2});
    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(6), rate48000, RoundingPolicy::Ceiling)),
              std::int64_t{2});
    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(-6), rate48000, RoundingPolicy::Floor)),
              std::int64_t{-2});
    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(-6), rate48000, RoundingPolicy::Nearest)),
              std::int64_t{-1});
    EXPECT_FALSE(projectTimeToSampleIndex(projectTicks(6), rate48000,
                                          RoundingPolicy::Exact));

    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(5), rate96000, RoundingPolicy::Exact)),
              std::int64_t{2});
    EXPECT_EQ(requireTicks(projectTimeToSampleIndex(
                  projectTicks(1), rate96000, RoundingPolicy::Ceiling)),
              std::int64_t{1});
}

TEST(TimeConversionTests, ConvertsSampleIndexTimestamps)
{
    const SampleRate rate48000 = SampleRate::hz48000();
    const auto sample = sampleIndexToTimestamp(3, rate48000);

    ASSERT_TRUE(sample);
    EXPECT_EQ(sample.value().ticks(), std::int64_t{3});
    EXPECT_EQ(sample.value().timebase().secondsPerTick(),
              Rational::fromFraction(1, 48000).value());

    EXPECT_EQ(requireTicks(timestampToSampleIndex(
                  sample.value(), rate48000, RoundingPolicy::Exact)),
              std::int64_t{3});
    EXPECT_EQ(requireTicks(timestampToSampleIndex(
                  timestamp(1, Timebase::milliseconds()), rate48000,
                  RoundingPolicy::Exact)),
              std::int64_t{48});
    EXPECT_EQ(requireTicks(timestampToSampleIndex(
                  timestamp(-1, Timebase::milliseconds()), rate48000,
                  RoundingPolicy::Exact)),
              std::int64_t{-48});
}

TEST(TimeConversionTests, RejectsInvalidTimebasesRatesAndPolicies)
{
    EXPECT_FALSE(convertTicks(1, Timebase{}, Timebase::seconds(),
                              RoundingPolicy::Exact));
    EXPECT_FALSE(convertTicks(1, Timebase::seconds(), Timebase{},
                              RoundingPolicy::Exact));
    EXPECT_FALSE(convertTicks(1, Timebase::seconds(),
                              Timebase::milliseconds(),
                              static_cast<RoundingPolicy>(99)));
    EXPECT_FALSE(convert(Timestamp{}, Timebase::seconds(),
                         RoundingPolicy::Exact));
    EXPECT_FALSE(frameIndexToTimestamp(1, FrameRate{}));
    EXPECT_FALSE(timestampToFrameIndex(timestamp(1, Timebase::seconds()),
                                       FrameRate{}, RoundingPolicy::Exact));
    EXPECT_FALSE(sampleIndexToTimestamp(1, SampleRate{}));
    EXPECT_FALSE(timestampToSampleIndex(timestamp(1, Timebase::seconds()),
                                        SampleRate{}, RoundingPolicy::Exact));
}

TEST(TimeConversionTests, DetectsConversionOverflow)
{
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();

    EXPECT_FALSE(convertTicks(kMax, Timebase::seconds(), Timebase::project(),
                              RoundingPolicy::Exact));
    EXPECT_FALSE(convertTicks(kMin, Timebase::seconds(), Timebase::project(),
                              RoundingPolicy::Exact));
    EXPECT_FALSE(toProjectTime(timestamp(kMax, Timebase::seconds()),
                               RoundingPolicy::Exact));
    EXPECT_FALSE(frameIndexToProjectTime(kMax, FrameRate::film24(),
                                         RoundingPolicy::Exact));

    EXPECT_EQ(requireTicks(convertTicks(kMax, Timebase::project(),
                                        Timebase::project(),
                                        RoundingPolicy::Exact)),
              kMax);
    EXPECT_EQ(requireTicks(convertTicks(kMin, Timebase::project(),
                                        Timebase::project(),
                                        RoundingPolicy::Exact)),
              kMin);
    EXPECT_FALSE(convertTicks(kMax, Timebase::project(), Timebase::seconds(),
                              RoundingPolicy::Exact));
    EXPECT_EQ(requireTicks(convertTicks(kMax, Timebase::project(),
                                        Timebase::seconds(),
                                        RoundingPolicy::TowardZero)),
              kMax / keymist::core::types::kTimeTicksPerSecond);
}

TEST(TimeConversionTests, ReportsRoundingPolicyNames)
{
    EXPECT_TRUE(isKnownRoundingPolicy(RoundingPolicy::TowardZero));
    EXPECT_TRUE(isKnownRoundingPolicy(RoundingPolicy::Floor));
    EXPECT_TRUE(isKnownRoundingPolicy(RoundingPolicy::Ceiling));
    EXPECT_TRUE(isKnownRoundingPolicy(RoundingPolicy::Nearest));
    EXPECT_TRUE(isKnownRoundingPolicy(RoundingPolicy::Exact));
    EXPECT_FALSE(isKnownRoundingPolicy(static_cast<RoundingPolicy>(99)));

    EXPECT_EQ(toString(RoundingPolicy::TowardZero), "TowardZero");
    EXPECT_EQ(toString(RoundingPolicy::Floor), "Floor");
    EXPECT_EQ(toString(RoundingPolicy::Ceiling), "Ceiling");
    EXPECT_EQ(toString(RoundingPolicy::Nearest), "Nearest");
    EXPECT_EQ(toString(RoundingPolicy::Exact), "Exact");
    EXPECT_EQ(toString(static_cast<RoundingPolicy>(99)),
              "UnknownRoundingPolicy");
}

} // namespace
