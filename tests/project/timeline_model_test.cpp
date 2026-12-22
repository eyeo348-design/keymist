#include "ProjectTestSupport.h"

#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/Clip.h"
#include "keymist/project/Marker.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectValidation.h"
#include "keymist/project/Sequence.h"
#include "keymist/project/Track.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <string>

namespace
{

using keymist::core::types::LinkGroupId;
using keymist::core::types::MediaId;
using keymist::core::types::MediaSourceId;
using keymist::core::types::SequenceId;
using keymist::core::types::TimeRange;
using keymist::core::types::TimeValue;
using keymist::media::MediaAvailability;
using keymist::media::MediaCategory;
using keymist::media::MetadataStatus;
using keymist::project::Clip;
using keymist::project::ClipType;
using keymist::project::Marker;
using keymist::project::ProjectDocument;
using keymist::project::Sequence;
using keymist::project::test_support::addSource;
using keymist::project::test_support::makeAsset;
using keymist::project::test_support::makeClip;
using keymist::project::test_support::makeLinkGroupId;
using keymist::project::test_support::makeMarker;
using keymist::project::test_support::makeMarkerId;
using keymist::project::test_support::makeMediaId;
using keymist::project::test_support::makeMediaSource;
using keymist::project::test_support::makeMediaSourceId;
using keymist::project::test_support::makeProject;
using keymist::project::test_support::makeSequence;
using keymist::project::test_support::makeTrack;
using keymist::project::TrackType;
using keymist::project::validateProject;
using keymist::project::ValidationCode;
using keymist::project::ValidationReport;
using keymist::project::ValidationSeverity;

struct Fixture
{
    ProjectDocument project;
    MediaId mediaId;
    MediaSourceId sourceId;
    SequenceId sequenceId;
};

Fixture makeTimelineProject(std::int64_t sourceDurationTicks = 2400000)
{
    Fixture fixture;
    fixture.project = makeProject();
    fixture.mediaId = makeMediaId();
    fixture.sourceId = makeMediaSourceId();

    addSource(fixture.project,
              makeMediaSource(fixture.sourceId, MediaAvailability::Available,
                              MediaCategory::Video,
                              TimeValue::fromTicks(sourceDurationTicks),
                              MetadataStatus::Detected));

    const auto rootId = fixture.project.mediaLibrary().rootBinId();
    EXPECT_TRUE(fixture.project.mediaLibrary().addAsset(
        makeAsset(fixture.mediaId, rootId, fixture.sourceId)));

    const auto sequence = fixture.project.addSequence("Timeline");
    EXPECT_TRUE(sequence);
    fixture.sequenceId = sequence.valueOr(SequenceId{});

    return fixture;
}

Sequence *sequenceOf(Fixture &fixture)
{
    return fixture.project.findSequence(fixture.sequenceId);
}

TEST(Clip, ExposesTimelineAndSourceTiming)
{
    const auto clip = makeClip(makeMediaId(), 1000, 500, 2500);

    EXPECT_TRUE(clip.isValid());
    EXPECT_EQ(clip.type(), ClipType::Video);
    EXPECT_TRUE(clip.isVideo());
    EXPECT_EQ(clip.timelineStart().ticks(), std::int64_t{1000});
    EXPECT_EQ(clip.timelineEnd().ticks(), std::int64_t{3000});
    EXPECT_EQ(clip.sourceIn().ticks(), std::int64_t{500});
    EXPECT_EQ(clip.sourceOut().ticks(), std::int64_t{2500});
    EXPECT_EQ(clip.sourceDuration().ticks(), std::int64_t{2000});
    EXPECT_FALSE(clip.linkGroup().has_value());
    EXPECT_TRUE(clip.markers().empty());
}

TEST(Clip, AudioAndVideoAreDistinctKinds)
{
    const auto video =
        makeClip(makeMediaId(), 0, 0, 100, "", ClipType::Video);
    const auto audio =
        makeClip(makeMediaId(), 0, 0, 100, "", ClipType::Audio);

    EXPECT_TRUE(video.isVideo());
    EXPECT_FALSE(video.isAudio());
    EXPECT_TRUE(audio.isAudio());
    EXPECT_FALSE(audio.isVideo());
}

TEST(Clip, LinkGroupIdentityIsOptionalAndValidated)
{
    const LinkGroupId groupId = makeLinkGroupId();
    const auto clip =
        makeClip(makeMediaId(), 0, 0, 100, "", ClipType::Video, groupId);

    ASSERT_TRUE(clip.linkGroup().has_value());
    EXPECT_EQ(*clip.linkGroup(), groupId);

    const auto cleared = clip.withLinkGroup(std::nullopt);
    ASSERT_TRUE(cleared);
    EXPECT_FALSE(cleared.value().linkGroup().has_value());

    EXPECT_FALSE(
        clip.withLinkGroup(LinkGroupId{}).hasValue());
}

TEST(Clip, MarkersUseSourceCoordinates)
{
    const auto clip = makeClip(makeMediaId(), 1000, 500, 2500);
    const auto marker = makeMarker("Sync point", 1000);

    const auto withMarker = clip.withAddedMarker(marker);
    ASSERT_TRUE(withMarker);
    ASSERT_EQ(withMarker.value().markers().size(), 1U);
    EXPECT_EQ(withMarker.value().markers().front().position().ticks(),
              std::int64_t{1000});
    EXPECT_TRUE(clip.markers().empty());

    EXPECT_FALSE(withMarker.value().withAddedMarker(marker).hasValue());
    EXPECT_FALSE(clip.withAddedMarker(makeMarker("Before", 499)).hasValue());
    EXPECT_FALSE(clip.withAddedMarker(makeMarker("At end", 2500)).hasValue());

    const auto removed = withMarker.value().withRemovedMarker(marker.id());
    ASSERT_TRUE(removed);
    EXPECT_TRUE(removed.value().markers().empty());
    EXPECT_FALSE(
        withMarker.value().withRemovedMarker(makeMarkerId()).hasValue());
}

TEST(Track, RejectsIncompatibleClipType)
{
    auto videoTrack = makeTrack("Video 1", TrackType::Video, 0);
    auto audioTrack = makeTrack("Audio 1", TrackType::Audio, 0);

    EXPECT_TRUE(
        videoTrack.addClip(makeClip(makeMediaId(), 0, 0, 100)));
    EXPECT_FALSE(videoTrack.addClip(makeClip(
        makeMediaId(), 0, 0, 100, "", ClipType::Audio)));

    EXPECT_TRUE(audioTrack.addClip(
        makeClip(makeMediaId(), 0, 0, 100, "", ClipType::Audio)));
    EXPECT_FALSE(audioTrack.addClip(makeClip(makeMediaId(), 0, 0, 100)));
}

TEST(Track, ComputesContentEndAndImplicitGaps)
{
    auto track = makeTrack("Video 1", TrackType::Video, 0);
    const auto mediaId = makeMediaId();

    ASSERT_TRUE(track.addClip(makeClip(mediaId, 0, 0, 100)));
    ASSERT_TRUE(track.addClip(makeClip(mediaId, 200, 0, 100)));

    EXPECT_EQ(track.contentEnd().ticks(), std::int64_t{300});

    const auto gaps = track.gaps();
    ASSERT_EQ(gaps.size(), 1U);
    EXPECT_EQ(gaps.front().start().ticks(), std::int64_t{100});
    EXPECT_EQ(gaps.front().end().ticks(), std::int64_t{200});

    ASSERT_TRUE(track.addClip(makeClip(mediaId, 100, 0, 100)));

    EXPECT_TRUE(track.gaps().empty());
    EXPECT_EQ(track.contentEnd().ticks(), std::int64_t{300});
}

TEST(Track, OverlappingClipsDoNotCreateGaps)
{
    auto track = makeTrack("Video 1", TrackType::Video, 0);
    const auto mediaId = makeMediaId();

    ASSERT_TRUE(track.addClip(makeClip(mediaId, 0, 0, 200)));
    ASSERT_TRUE(track.addClip(makeClip(mediaId, 100, 0, 100)));
    ASSERT_TRUE(track.addClip(makeClip(mediaId, 250, 0, 50)));

    const auto gaps = track.gaps();
    ASSERT_EQ(gaps.size(), 1U);
    EXPECT_EQ(gaps.front().start().ticks(), std::int64_t{200});
    EXPECT_EQ(gaps.front().end().ticks(), std::int64_t{250});
    EXPECT_EQ(track.contentEnd().ticks(), std::int64_t{300});
}

TEST(Sequence, ComputesEffectiveDuration)
{
    auto sequence = makeSequence();

    EXPECT_EQ(sequence.contentEnd().ticks(), std::int64_t{0});
    EXPECT_EQ(sequence.duration().ticks(), std::int64_t{0});

    auto track = makeTrack("Video 1", TrackType::Video, 0);
    const auto mediaId = makeMediaId();

    ASSERT_TRUE(track.addClip(makeClip(mediaId, 0, 0, 100)));
    ASSERT_TRUE(track.addClip(makeClip(mediaId, 500, 0, 100)));
    ASSERT_TRUE(sequence.addTrack(track));

    EXPECT_EQ(sequence.contentEnd().ticks(), std::int64_t{600});
    EXPECT_EQ(sequence.duration().ticks(), std::int64_t{600});

    ASSERT_TRUE(sequence.setExplicitEnd(TimeValue::fromTicks(1000)));
    EXPECT_EQ(sequence.explicitEnd()->ticks(), std::int64_t{1000});
    EXPECT_EQ(sequence.duration().ticks(), std::int64_t{1000});
    EXPECT_EQ(sequence.contentEnd().ticks(), std::int64_t{600});

    ASSERT_TRUE(sequence.setExplicitEnd(TimeValue::fromTicks(100)));
    EXPECT_EQ(sequence.duration().ticks(), std::int64_t{100});

    ASSERT_TRUE(sequence.setExplicitEnd(std::nullopt));
    EXPECT_EQ(sequence.duration().ticks(), std::int64_t{600});

    EXPECT_FALSE(
        sequence.setExplicitEnd(TimeValue::fromTicks(-1)).hasValue());
}

TEST(Sequence, OwnsMarkersWithStableIdentity)
{
    auto sequence = makeSequence();
    const auto marker = makeMarker("Intro", 1000);

    ASSERT_TRUE(sequence.addMarker(marker));
    EXPECT_EQ(sequence.markers().size(), 1U);
    ASSERT_NE(sequence.findMarker(marker.id()), nullptr);
    EXPECT_EQ(sequence.findMarker(marker.id())->name(), "Intro");

    EXPECT_FALSE(sequence.addMarker(marker).hasValue());

    ASSERT_TRUE(sequence.removeMarker(marker.id()));
    EXPECT_TRUE(sequence.markers().empty());
    EXPECT_EQ(sequence.findMarker(marker.id()), nullptr);
    EXPECT_FALSE(sequence.removeMarker(marker.id()).hasValue());
}

TEST(Marker, RejectsInvalidIdentityAndNegativePosition)
{
    const Marker marker;
    EXPECT_FALSE(marker.isValid());

    const auto generated = Marker::create("Marker", TimeValue::fromTicks(10));
    ASSERT_TRUE(generated);
    EXPECT_TRUE(generated.value().isValid());

    EXPECT_FALSE(Marker::create(keymist::core::types::MarkerId{}, "Marker",
                                TimeValue::fromTicks(10))
                     .hasValue());
    EXPECT_FALSE(Marker::create("Marker", TimeValue::fromTicks(-1)).hasValue());
    EXPECT_FALSE(generated.value().withPosition(TimeValue::fromTicks(-1))
                     .hasValue());
}

TEST(ProjectValidation, LinkedAudioAndVideoClipsAreValid)
{
    auto fixture = makeTimelineProject();
    auto *sequence = sequenceOf(fixture);
    ASSERT_NE(sequence, nullptr);

    const LinkGroupId linkGroup = makeLinkGroupId();

    auto videoTrack = makeTrack("Video 1", TrackType::Video, 0);
    ASSERT_TRUE(videoTrack.addClip(makeClip(
        fixture.mediaId, 0, 0, 240000, "", ClipType::Video, linkGroup)));

    auto audioTrack = makeTrack("Audio 1", TrackType::Audio, 0);
    ASSERT_TRUE(audioTrack.addClip(makeClip(
        fixture.mediaId, 0, 0, 240000, "", ClipType::Audio, linkGroup)));

    ASSERT_TRUE(sequence->addTrack(videoTrack));
    ASSERT_TRUE(sequence->addTrack(audioTrack));

    const auto report = validateProject(fixture.project);
    EXPECT_TRUE(report.empty());
    EXPECT_TRUE(report.isValid());
}

TEST(ProjectValidation, IncompleteLinkGroupIsAWarning)
{
    auto fixture = makeTimelineProject();
    auto *sequence = sequenceOf(fixture);
    ASSERT_NE(sequence, nullptr);

    auto videoTrack = makeTrack("Video 1", TrackType::Video, 0);
    ASSERT_TRUE(videoTrack.addClip(makeClip(
        fixture.mediaId, 0, 0, 240000, "", ClipType::Video,
        makeLinkGroupId())));
    ASSERT_TRUE(sequence->addTrack(videoTrack));

    const auto report = validateProject(fixture.project);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::IncompleteLinkGroup));
}

TEST(ProjectValidation, LinkGroupRulesAreEnforced)
{
    auto fixture = makeTimelineProject();
    auto *sequence = sequenceOf(fixture);
    ASSERT_NE(sequence, nullptr);

    const LinkGroupId linkGroup = makeLinkGroupId();

    auto videoTrack = makeTrack("Video 1", TrackType::Video, 0);
    ASSERT_TRUE(videoTrack.addClip(makeClip(
        fixture.mediaId, 0, 0, 240000, "", ClipType::Video, linkGroup)));
    ASSERT_TRUE(videoTrack.addClip(makeClip(
        fixture.mediaId, 500, 0, 240000, "", ClipType::Video, linkGroup)));

    auto audioTrack = makeTrack("Audio 1", TrackType::Audio, 0);
    ASSERT_TRUE(audioTrack.addClip(makeClip(
        fixture.mediaId, 0, 0, 240000, "", ClipType::Audio, linkGroup)));

    ASSERT_TRUE(sequence->addTrack(videoTrack));
    ASSERT_TRUE(sequence->addTrack(audioTrack));

    const auto report = validateProject(fixture.project);
    EXPECT_FALSE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::LinkGroupDuplicateTrack));
    EXPECT_TRUE(report.contains(ValidationCode::LinkedClipsOutOfSync));
}

TEST(ProjectValidation, ContentBeyondExplicitEndIsAWarning)
{
    auto fixture = makeTimelineProject();
    auto *sequence = sequenceOf(fixture);
    ASSERT_NE(sequence, nullptr);

    auto videoTrack = makeTrack("Video 1", TrackType::Video, 0);
    ASSERT_TRUE(videoTrack.addClip(
        makeClip(fixture.mediaId, 0, 0, 240000)));
    ASSERT_TRUE(sequence->addTrack(videoTrack));
    ASSERT_TRUE(sequence->setExplicitEnd(TimeValue::fromTicks(100000)));

    const auto report = validateProject(fixture.project);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::ContentBeyondSequenceEnd));
}

TEST(ProjectValidation, TimelineOverflowIsAnError)
{
    auto fixture = makeTimelineProject();
    auto *sequence = sequenceOf(fixture);
    ASSERT_NE(sequence, nullptr);

    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();

    auto videoTrack = makeTrack("Video 1", TrackType::Video, 0);
    ASSERT_TRUE(videoTrack.addClip(
        makeClip(fixture.mediaId, kMax - 10, 0, 100)));
    ASSERT_TRUE(sequence->addTrack(videoTrack));

    const auto report = validateProject(fixture.project);
    EXPECT_FALSE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::TimelineRangeOverflow));
}

TEST(ProjectValidation, ClipMarkerOutsideTrimmedRangeIsAnError)
{
    auto fixture = makeTimelineProject();
    auto *sequence = sequenceOf(fixture);
    ASSERT_NE(sequence, nullptr);

    auto videoTrack = makeTrack("Video 1", TrackType::Video, 0);
    auto clip = makeClip(fixture.mediaId, 0, 0, 1000);
    const auto marker = makeMarker("Cut", 500);
    const auto marked = clip.withAddedMarker(marker);
    ASSERT_TRUE(marked);

    const auto trimmed = marked.value().withSourceRange(
        TimeRange::fromBounds(TimeValue::fromTicks(0),
                              TimeValue::fromTicks(400))
            .valueOr(TimeRange{}));
    ASSERT_TRUE(trimmed);
    ASSERT_TRUE(videoTrack.addClip(trimmed.value()));
    ASSERT_TRUE(sequence->addTrack(videoTrack));

    const auto report = validateProject(fixture.project);
    EXPECT_FALSE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::ClipMarkerOutOfRange));
}

TEST(ProjectDocument, SequenceWithMarkersCannotBeRemovedSilently)
{
    auto project = makeProject();
    const auto sequence = project.addSequence("Marked");
    ASSERT_TRUE(sequence);
    ASSERT_TRUE(project.findSequence(sequence.value())->addMarker(
        makeMarker("Marker", 0)));

    EXPECT_FALSE(project.removeSequence(sequence.value()).hasValue());
    EXPECT_TRUE(project
                    .findSequence(sequence.value())
                    ->removeMarker(
                        project.findSequence(sequence.value())->markers().front()
                            .id()));
    EXPECT_TRUE(project.removeSequence(sequence.value()));
}

} // namespace
