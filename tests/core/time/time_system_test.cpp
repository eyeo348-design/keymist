#include "keymist/core/time/TimeSystem.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace
{

using keymist::core::time::FrameRate;
using keymist::core::time::frameIndexToProjectTime;
using keymist::core::time::RoundingPolicy;
using keymist::core::time::SampleRate;
using keymist::core::time::Timebase;
using keymist::core::time::Timestamp;
using keymist::core::types::TimeValue;

TEST(TimeSystemTests, ConvenienceHeaderExposesCompleteSystem)
{
    const Timebase project = Timebase::project();
    const Timestamp zero = Timestamp::zero(project).valueOr(Timestamp{});
    const auto frame = FrameRate::film24().frameDuration();
    const auto sample = SampleRate::hz48000().sampleDuration();
    const auto frameTime =
        frameIndexToProjectTime(1, FrameRate::film24(), RoundingPolicy::Exact);

    ASSERT_TRUE(zero.isValid());
    ASSERT_TRUE(frame);
    ASSERT_TRUE(sample);
    ASSERT_TRUE(frameTime);

    EXPECT_EQ(zero.ticks(), std::int64_t{0});
    EXPECT_EQ(frame.value().secondsPerTick().numerator(), 1);
    EXPECT_EQ(sample.value().secondsPerTick().denominator(), 48000);
    EXPECT_EQ(frameTime.value(), TimeValue::fromTicks(10000));
}

} // namespace
