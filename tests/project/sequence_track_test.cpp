#include "ProjectTestSupport.h"

#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/Sequence.h"
#include "keymist/project/Track.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

namespace
{

using keymist::core::types::TimeValue;
using keymist::project::Clip;
using keymist::project::ClipType;
using keymist::project::Sequence;
using keymist::project::test_support::makeClip;
using keymist::project::test_support::makeConfig;
using keymist::project::test_support::makeMediaId;
using keymist::project::test_support::makeSequence;
using keymist::project::test_support::makeTrack;
using keymist::project::Track;
using keymist::project::TrackType;

TEST(Track, CreateAndStateChanges)
{
    const auto track = Track::create("Video 1", TrackType::Video, 0);
    ASSERT_TRUE(track);
    EXPECT_TRUE(track.value().isValid());
    EXPECT_TRUE(track.value().isVideo());
    EXPECT_TRUE(track.value().isEnabled());
    EXPECT_FALSE(track.value().isLocked());
    EXPECT_FALSE(track.value().isMuted());

    auto editable = track.value();
    EXPECT_TRUE(editable.rename("Main Video"));
    EXPECT_EQ(editable.name(), "Main Video");
    EXPECT_FALSE(editable.rename("").hasValue());

    editable.setEnabled(false);
    editable.setLocked(true);
    EXPECT_FALSE(editable.isEnabled());
    EXPECT_TRUE(editable.isLocked());

    EXPECT_FALSE(editable.setMuted(true).hasValue());
}

TEST(Track, AudioTracksSupportMute)
{
    const auto track = Track::create("Audio 1", TrackType::Audio, 0);
    ASSERT_TRUE(track);

    auto editable = track.value();
    EXPECT_TRUE(editable.isAudio());
    EXPECT_TRUE(editable.setMuted(true));
    EXPECT_TRUE(editable.isMuted());
    EXPECT_TRUE(editable.setMuted(false));
    EXPECT_FALSE(editable.isMuted());
}

TEST(Track, AddFindAndRemoveClips)
{
    auto track = makeTrack("Video 1", TrackType::Video, 0);
    const auto mediaId = makeMediaId();
    const auto clip = makeClip(mediaId, 0, 0, 240000);

    EXPECT_TRUE(track.addClip(clip));
    EXPECT_EQ(track.clips().size(), 1U);
    ASSERT_NE(track.findClip(clip.id()), nullptr);
    EXPECT_EQ(track.findClip(clip.id())->mediaId(), mediaId);

    EXPECT_TRUE(track.removeClip(clip.id()));
    EXPECT_TRUE(track.clips().empty());
    EXPECT_EQ(track.findClip(clip.id()), nullptr);
    EXPECT_FALSE(track.removeClip(clip.id()).hasValue());
}

TEST(Track, RejectsDuplicateClipIdentityAndInvalidClip)
{
    auto track = makeTrack("Video 1", TrackType::Video, 0);
    const auto mediaId = makeMediaId();
    const auto clip = makeClip(mediaId, 0, 0, 240000);

    EXPECT_TRUE(track.addClip(clip));

    const auto duplicate =
        Clip::create(clip.id(), mediaId, ClipType::Video,
                     TimeValue::fromTicks(100), clip.sourceRange());
    ASSERT_TRUE(duplicate);
    EXPECT_FALSE(track.addClip(duplicate.value()).hasValue());

    EXPECT_FALSE(track.addClip(Clip{}).hasValue());
}

TEST(Sequence, AddFindAndRemoveTracks)
{
    auto sequence = makeSequence();
    EXPECT_TRUE(sequence.isValid());

    const auto video = makeTrack("Video 1", TrackType::Video, 0);
    EXPECT_TRUE(sequence.addTrack(video));
    EXPECT_EQ(sequence.tracks().size(), 1U);

    ASSERT_NE(sequence.findTrack(video.id()), nullptr);
    EXPECT_EQ(sequence.findTrack(video.id())->id(), video.id());

    EXPECT_TRUE(sequence.removeTrack(video.id()));
    EXPECT_TRUE(sequence.tracks().empty());
    EXPECT_FALSE(sequence.removeTrack(video.id()).hasValue());
}

TEST(Sequence, TracksHaveStableIdentityAndExplicitOrder)
{
    auto sequence = makeSequence();
    const auto first = makeTrack("Video 1", TrackType::Video, 0);
    const auto second = makeTrack("Video 2", TrackType::Video, 1);
    const auto audio = makeTrack("Audio 1", TrackType::Audio, 0);

    EXPECT_TRUE(sequence.addTrack(first));
    EXPECT_TRUE(sequence.addTrack(second));
    EXPECT_TRUE(sequence.addTrack(audio));

    EXPECT_EQ(sequence.findTrack(first.id())->order(), 0U);
    EXPECT_EQ(sequence.findTrack(second.id())->order(), 1U);
    EXPECT_EQ(sequence.findTrack(audio.id())->order(), 0U);
}

TEST(Sequence, RejectsDuplicateTrackIdentityAndOrder)
{
    auto sequence = makeSequence();
    const auto first = makeTrack("Video 1", TrackType::Video, 0);
    EXPECT_TRUE(sequence.addTrack(first));

    const auto duplicateId = Track::create(first.id(), "Video 2",
                                           TrackType::Video, 1);
    ASSERT_TRUE(duplicateId);
    EXPECT_FALSE(sequence.addTrack(duplicateId.value()).hasValue());

    const auto duplicateOrder = makeTrack("Video 3", TrackType::Video, 0);
    EXPECT_FALSE(sequence.addTrack(duplicateOrder).hasValue());

    const auto sameOrderOtherType =
        makeTrack("Audio 1", TrackType::Audio, 0);
    EXPECT_TRUE(sequence.addTrack(sameOrderOtherType));
}

TEST(Sequence, RejectsRemovingNonEmptyTrack)
{
    auto sequence = makeSequence();
    auto track = makeTrack("Video 1", TrackType::Video, 0);
    const auto clip = makeClip(makeMediaId(), 0, 0, 240000);
    ASSERT_TRUE(track.addClip(clip));
    ASSERT_TRUE(sequence.addTrack(track));

    EXPECT_FALSE(sequence.removeTrack(track.id()).hasValue());
    ASSERT_NE(sequence.findTrack(track.id()), nullptr);
}

TEST(Sequence, RenameAndConfigUpdatesKeepIdentity)
{
    auto sequence = makeSequence("Original");
    const auto id = sequence.id();

    EXPECT_TRUE(sequence.rename("Renamed"));
    EXPECT_EQ(sequence.name(), "Renamed");
    EXPECT_EQ(sequence.id(), id);

    EXPECT_TRUE(sequence.setConfig(makeConfig()));
    EXPECT_EQ(sequence.id(), id);

    EXPECT_FALSE(sequence.rename("").hasValue());
    EXPECT_FALSE(sequence.setConfig(keymist::core::video::SequenceConfig{})
                     .hasValue());
}

TEST(Sequence, DefaultAndInvalidValuesAreRejected)
{
    const Sequence sequence;
    EXPECT_FALSE(sequence.isValid());

    EXPECT_FALSE(
        Sequence::create("Sequence", keymist::core::video::SequenceConfig{})
            .hasValue());
    EXPECT_FALSE(Sequence::create("", makeConfig()).hasValue());
}

} // namespace
