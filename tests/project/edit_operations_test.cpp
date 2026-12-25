#include "ProjectTestSupport.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/edit/EditOperations.h"

#include <gtest/gtest.h>

#include <utility>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::ClipId;
using keymist::core::types::MediaId;
using keymist::core::types::SequenceId;
using keymist::core::types::TimeRange;
using keymist::core::types::TimeValue;
using keymist::core::types::TrackId;
using keymist::project::ClipType;
using keymist::project::edit::EditOpType;
using keymist::project::test_support::makeAsset;
using keymist::project::test_support::makeClip;
using keymist::project::test_support::makeMediaId;
using keymist::project::test_support::makeMediaSourceId;
using keymist::project::test_support::makeProject;
using keymist::project::test_support::makeTrack;

TEST(EditOperations, AddClipProducesForwardAndInverse)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();
    const MediaId mediaId = makeMediaId();

    const auto rootId = project.mediaLibrary().rootBinId();
    EXPECT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, makeMediaSourceId())));

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    auto trackObj =
        makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    const TrackId trackId = trackObj.id();
    ASSERT_TRUE(
        project.findSequence(sequenceId)->addTrack(std::move(trackObj)));

    const auto result = keymist::project::edit::addClip(project, {
        .sequenceId = sequenceId,
        .trackId = trackId,
        .mediaId = mediaId,
        .clipType = ClipType::Video,
        .timelineStart = TimeValue::fromTicks(1000),
        .sourceRange = TimeRange::fromBounds(TimeValue::fromTicks(0),
                                             TimeValue::fromTicks(500))
            .value(),
        .name = "Clip 1",
    });

    ASSERT_TRUE(result) << result.error().format();

    auto operation = result.value();
    EXPECT_EQ(operation.type, EditOpType::AddClip);

    auto forward =
        std::get<keymist::project::edit::AddClipData>(operation.forward);
    EXPECT_EQ(forward.sequenceId, sequenceId);
    EXPECT_EQ(forward.trackId, trackId);
    EXPECT_EQ(forward.mediaId, mediaId);
    EXPECT_EQ(forward.clipType, ClipType::Video);
    EXPECT_EQ(forward.timelineStart.ticks(), std::int64_t{1000});
    EXPECT_EQ(forward.name, "Clip 1");

    auto inverse =
        std::get<keymist::project::edit::RemoveClipData>(operation.inverse);
    EXPECT_TRUE(inverse.clipId.isValid());
    EXPECT_EQ(inverse.trackId, trackId);
    EXPECT_EQ(inverse.mediaId, mediaId);
    EXPECT_EQ(inverse.timelineStart.ticks(), std::int64_t{1000});

    keymist::project::Sequence *seq =
        project.findSequence(sequenceId);
    ASSERT_NE(seq, nullptr);
    keymist::project::Track *tr = seq->findTrack(trackId);
    ASSERT_NE(tr, nullptr);
    ASSERT_NE(tr->findClip(inverse.clipId), nullptr);
}

TEST(EditOperations, RemoveClipProducesForwardAndInverse)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();
    const MediaId mediaId = makeMediaId();

    const auto rootId = project.mediaLibrary().rootBinId();
    EXPECT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, makeMediaSourceId())));

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    auto trackObj =
        makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    const TrackId trackId = trackObj.id();
    ASSERT_TRUE(
        project.findSequence(sequenceId)->addTrack(std::move(trackObj)));

    const auto clip = makeClip(mediaId, 1000, 0, 500);
    ASSERT_TRUE(clip.isValid());

    keymist::project::Sequence *seq =
        project.findSequence(sequenceId);
    ASSERT_NE(seq, nullptr);
    keymist::project::Track *tr = seq->findTrack(trackId);
    ASSERT_NE(tr, nullptr);
    ASSERT_TRUE(tr->addClip(clip));

    const auto result = keymist::project::edit::removeClip(project, {
        .sequenceId = sequenceId,
        .trackId = trackId,
        .clipId = clip.id(),
        .mediaId = clip.mediaId(),
        .clipType = clip.type(),
        .timelineStart = clip.timelineStart(),
        .sourceRange = clip.sourceRange(),
        .name = clip.name(),
    });

    ASSERT_TRUE(result) << result.error().format();

    auto operation = result.value();
    EXPECT_EQ(operation.type, EditOpType::RemoveClip);

    auto forward =
        std::get<keymist::project::edit::RemoveClipData>(operation.forward);
    EXPECT_EQ(forward.clipId, clip.id());

    auto inverse =
        std::get<keymist::project::edit::AddClipData>(operation.inverse);
    EXPECT_EQ(inverse.mediaId, clip.mediaId());
    EXPECT_EQ(inverse.clipType, clip.type());
    EXPECT_EQ(inverse.timelineStart.ticks(), clip.timelineStart().ticks());

    EXPECT_EQ(tr->findClip(clip.id()), nullptr);
}

TEST(EditOperations, MoveClipSwapsFromAndToInInverse)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();
    const MediaId mediaId = makeMediaId();

    const auto rootId = project.mediaLibrary().rootBinId();
    EXPECT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, makeMediaSourceId())));

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    auto trackObj =
        makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    const TrackId trackId = trackObj.id();
    ASSERT_TRUE(
        project.findSequence(sequenceId)->addTrack(std::move(trackObj)));

    const auto clip = makeClip(mediaId, 1000, 0, 500);
    ASSERT_TRUE(clip.isValid());

    keymist::project::Sequence *seq =
        project.findSequence(sequenceId);
    ASSERT_NE(seq, nullptr);
    keymist::project::Track *tr = seq->findTrack(trackId);
    ASSERT_NE(tr, nullptr);
    ASSERT_TRUE(tr->addClip(clip));

    const auto result = keymist::project::edit::moveClip(project, {
        .sequenceId = sequenceId,
        .clipId = clip.id(),
        .from = TimeValue::fromTicks(1000),
        .to = TimeValue::fromTicks(3000),
    });

    ASSERT_TRUE(result) << result.error().format();

    auto operation = result.value();
    EXPECT_EQ(operation.type, EditOpType::MoveClip);

    auto forward =
        std::get<keymist::project::edit::MoveClipData>(operation.forward);
    EXPECT_EQ(forward.from.ticks(), std::int64_t{1000});
    EXPECT_EQ(forward.to.ticks(), std::int64_t{3000});

    auto inverse =
        std::get<keymist::project::edit::MoveClipData>(operation.inverse);
    EXPECT_EQ(inverse.from.ticks(), std::int64_t{3000});
    EXPECT_EQ(inverse.to.ticks(), std::int64_t{1000});

    keymist::project::Clip *moved = tr->findClip(clip.id());
    ASSERT_NE(moved, nullptr);
    EXPECT_EQ(moved->timelineStart().ticks(), std::int64_t{3000});
}

TEST(EditOperations, TrimClipSwapsFromAndToInInverse)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();
    const MediaId mediaId = makeMediaId();

    const auto rootId = project.mediaLibrary().rootBinId();
    EXPECT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, makeMediaSourceId())));

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    auto trackObj =
        makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    const TrackId trackId = trackObj.id();
    ASSERT_TRUE(
        project.findSequence(sequenceId)->addTrack(std::move(trackObj)));

    const auto clip = makeClip(mediaId, 1000, 0, 500);
    ASSERT_TRUE(clip.isValid());

    keymist::project::Sequence *seq =
        project.findSequence(sequenceId);
    ASSERT_NE(seq, nullptr);
    keymist::project::Track *tr = seq->findTrack(trackId);
    ASSERT_NE(tr, nullptr);
    ASSERT_TRUE(tr->addClip(clip));

    const auto newRange =
        TimeRange::fromBounds(TimeValue::fromTicks(100),
                              TimeValue::fromTicks(400))
            .value();

    const auto result = keymist::project::edit::trimClip(project, {
        .sequenceId = sequenceId,
        .clipId = clip.id(),
        .from = clip.sourceRange(),
        .to = newRange,
    });

    ASSERT_TRUE(result) << result.error().format();

    auto operation = result.value();
    EXPECT_EQ(operation.type, EditOpType::TrimClip);

    auto forward =
        std::get<keymist::project::edit::TrimClipData>(operation.forward);
    EXPECT_EQ(forward.from.start().ticks(), std::int64_t{0});
    EXPECT_EQ(forward.from.end().ticks(), std::int64_t{500});
    EXPECT_EQ(forward.to.start().ticks(), std::int64_t{100});
    EXPECT_EQ(forward.to.end().ticks(), std::int64_t{400});

    auto inverse =
        std::get<keymist::project::edit::TrimClipData>(operation.inverse);
    EXPECT_EQ(inverse.from.start().ticks(), std::int64_t{100});
    EXPECT_EQ(inverse.from.end().ticks(), std::int64_t{400});
    EXPECT_EQ(inverse.to.start().ticks(), std::int64_t{0});
    EXPECT_EQ(inverse.to.end().ticks(), std::int64_t{500});

    keymist::project::Clip *trimmed = tr->findClip(clip.id());
    ASSERT_NE(trimmed, nullptr);
    EXPECT_EQ(trimmed->sourceRange().start().ticks(), std::int64_t{100});
    EXPECT_EQ(trimmed->sourceRange().end().ticks(), std::int64_t{400});
}

TEST(EditOperations, RejectsAddClipWithInvalidSequence)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();
    const MediaId mediaId = makeMediaId();

    const auto rootId = project.mediaLibrary().rootBinId();
    EXPECT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, makeMediaSourceId())));

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    auto trackObj =
        makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    const TrackId trackId = trackObj.id();
    ASSERT_TRUE(
        project.findSequence(sequenceId)->addTrack(std::move(trackObj)));

    const auto result = keymist::project::edit::addClip(project, {
        .sequenceId = SequenceId{},
        .trackId = trackId,
        .mediaId = mediaId,
        .clipType = ClipType::Video,
        .timelineStart = TimeValue::fromTicks(1000),
        .sourceRange = TimeRange::fromBounds(TimeValue::fromTicks(0),
                                             TimeValue::fromTicks(500))
            .value(),
    });

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(EditOperations, RejectsAddClipWithInvalidTrack)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();
    const MediaId mediaId = makeMediaId();

    const auto rootId = project.mediaLibrary().rootBinId();
    EXPECT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, makeMediaSourceId())));

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    const auto result = keymist::project::edit::addClip(project, {
        .sequenceId = sequenceId,
        .trackId = TrackId{},
        .mediaId = mediaId,
        .clipType = ClipType::Video,
        .timelineStart = TimeValue::fromTicks(1000),
        .sourceRange = TimeRange::fromBounds(TimeValue::fromTicks(0),
                                             TimeValue::fromTicks(500))
            .value(),
    });

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(EditOperations, RejectsMoveClipWithUnknownClip)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    const auto result = keymist::project::edit::moveClip(project, {
        .sequenceId = sequenceId,
        .clipId = ClipId{},
        .from = TimeValue::fromTicks(1000),
        .to = TimeValue::fromTicks(3000),
    });

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(EditOperations, RejectsTrimClipWithUnknownClip)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    const auto result = keymist::project::edit::trimClip(project, {
        .sequenceId = sequenceId,
        .clipId = ClipId{},
        .from = TimeRange::fromBounds(TimeValue::fromTicks(0),
                                      TimeValue::fromTicks(500))
            .value(),
        .to = TimeRange::fromBounds(TimeValue::fromTicks(100),
                                    TimeValue::fromTicks(400))
            .value(),
    });

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST(EditOperations, InverseOfAddIsRemove)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();
    const MediaId mediaId = makeMediaId();

    const auto rootId = project.mediaLibrary().rootBinId();
    EXPECT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, makeMediaSourceId())));

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    auto trackObj =
        makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    const TrackId trackId = trackObj.id();
    ASSERT_TRUE(
        project.findSequence(sequenceId)->addTrack(std::move(trackObj)));

    const auto addResult = keymist::project::edit::addClip(project, {
        .sequenceId = sequenceId,
        .trackId = trackId,
        .mediaId = mediaId,
        .clipType = ClipType::Video,
        .timelineStart = TimeValue::fromTicks(1000),
        .sourceRange = TimeRange::fromBounds(TimeValue::fromTicks(0),
                                             TimeValue::fromTicks(500))
            .value(),
    });
    ASSERT_TRUE(addResult);

    auto operation = addResult.value();
    auto inverse =
        std::get<keymist::project::edit::RemoveClipData>(operation.inverse);

    const auto removeResult =
        keymist::project::edit::removeClip(project, inverse);
    ASSERT_TRUE(removeResult);

    keymist::project::Sequence *seq =
        project.findSequence(sequenceId);
    ASSERT_NE(seq, nullptr);
    const keymist::project::Track *tr = seq->findTrack(trackId);
    ASSERT_NE(tr, nullptr);
    EXPECT_EQ(tr->findClip(inverse.clipId), nullptr);
}

TEST(EditOperations, InverseOfRemoveIsAdd)
{
    keymist::project::ProjectDocument project =
        keymist::project::test_support::makeProject();
    const MediaId mediaId = makeMediaId();

    const auto rootId = project.mediaLibrary().rootBinId();
    EXPECT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, makeMediaSourceId())));

    const auto sequence = project.addSequence("Timeline");
    ASSERT_TRUE(sequence);
    const SequenceId sequenceId = sequence.value();

    auto trackObj =
        makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    const TrackId trackId = trackObj.id();
    ASSERT_TRUE(
        project.findSequence(sequenceId)->addTrack(std::move(trackObj)));

    const auto clip = makeClip(mediaId, 1000, 0, 500);
    ASSERT_TRUE(clip.isValid());

    keymist::project::Sequence *seq =
        project.findSequence(sequenceId);
    ASSERT_NE(seq, nullptr);
    keymist::project::Track *tr = seq->findTrack(trackId);
    ASSERT_NE(tr, nullptr);
    ASSERT_TRUE(tr->addClip(clip));

    const auto removeResult = keymist::project::edit::removeClip(project, {
        .sequenceId = sequenceId,
        .trackId = trackId,
        .clipId = clip.id(),
        .mediaId = clip.mediaId(),
        .clipType = clip.type(),
        .timelineStart = clip.timelineStart(),
        .sourceRange = clip.sourceRange(),
        .name = clip.name(),
    });
    ASSERT_TRUE(removeResult);

    auto operation = removeResult.value();
    auto inverse =
        std::get<keymist::project::edit::AddClipData>(operation.inverse);

    const auto addResult = keymist::project::edit::addClip(project, inverse);
    ASSERT_TRUE(addResult);

    ASSERT_NE(tr, nullptr);
    EXPECT_NE(tr->findClip(clip.id()), nullptr);
}

TEST(EditOperations, ReplaceClipPreservesTrackOrder)
{
    const MediaId mediaId = makeMediaId();
    const auto first = makeClip(mediaId, 0, 0, 500, "First");
    const auto second = makeClip(mediaId, 1000, 0, 500, "Second");
    ASSERT_TRUE(first.isValid());
    ASSERT_TRUE(second.isValid());

    auto track = makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    ASSERT_TRUE(track.addClip(first));
    ASSERT_TRUE(track.addClip(second));

    const auto replacement = first.withTimelineStart(TimeValue::fromTicks(100));
    ASSERT_TRUE(replacement) << replacement.error().format();
    ASSERT_TRUE(track.replaceClip(first.id(), replacement.value()));

    ASSERT_EQ(track.clips().size(), 2u);
    EXPECT_EQ(track.clips()[0].id(), first.id());
    EXPECT_EQ(track.clips()[0].timelineStart().ticks(), std::int64_t{100});
    EXPECT_EQ(track.clips()[1].id(), second.id());
}

TEST(EditOperations, ReplaceClipRejectsUnknownClipAndWrongType)
{
    const MediaId mediaId = makeMediaId();
    const auto clip = makeClip(mediaId, 0, 0, 500, "Clip");
    ASSERT_TRUE(clip.isValid());

    auto track = makeTrack("Video 1", keymist::project::TrackType::Video, 0);
    ASSERT_TRUE(track.addClip(clip));

    const auto unknown = track.replaceClip(ClipId{}, clip);
    ASSERT_FALSE(unknown);
    EXPECT_EQ(unknown.error().code(), ErrorCode::InvalidArgument);

    const auto audioClip =
        makeClip(mediaId, 0, 0, 500, "Audio", ClipType::Audio);
    ASSERT_TRUE(audioClip.isValid());

    const auto wrongType = track.replaceClip(clip.id(), audioClip);
    ASSERT_FALSE(wrongType);
    EXPECT_EQ(wrongType.error().code(), ErrorCode::InvalidArgument);
    ASSERT_EQ(track.clips().size(), 1u);
    EXPECT_EQ(track.clips().front().id(), clip.id());
}

} // namespace
