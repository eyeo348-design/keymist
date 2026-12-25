#include "ApplicationTestSupport.h"

#include "../project/ProjectTestSupport.h"
#include "TemporaryDirectory.h"

#include "keymist/application/EditOperationService.h"
#include "keymist/application/ProjectSession.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/types/Version.h"
#include "keymist/project/Clip.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectTypes.h"
#include "keymist/project/Sequence.h"
#include "keymist/project/Track.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>

namespace keymist::application
{
namespace
{

using core::errors::ErrorCode;
using core::types::ClipId;
using core::types::MediaId;
using core::types::SequenceId;
using core::types::TimeRange;
using core::types::TimeValue;
using core::types::TrackId;
using core::types::Version;
using project::ClipType;
using project::TrackType;
using project::test_support::makeAsset;
using project::test_support::makeClip;
using project::test_support::makeMediaId;
using project::test_support::makeMediaSource;
using project::test_support::makeMediaSourceId;
using project::test_support::makeTrack;
using test::TemporaryDirectory;
using test_support::wallClock;

class EditOperationsTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        now_ = wallClock(1700000000);
        session_ = std::make_unique<ProjectSession>(
            Version{0, 1, 0}, [this]() { return now_; });
        ASSERT_TRUE(session_->createNew("Edit Project"));
        ASSERT_TRUE(session_->saveAs(directory_.path() / "edit.keymist"));
        ASSERT_FALSE(session_->isModified());

        // Populate the project through a candidate document and publish it so
        // the session owns the only mutable project state.
        project::ProjectDocument draft = *session_->project();
        const auto rootId = draft.mediaLibrary().rootBinId();
        const auto sourceId = makeMediaSourceId();
        ASSERT_TRUE(draft.mediaCatalog().addSource(makeMediaSource(sourceId)));
        ASSERT_TRUE(draft.mediaLibrary().addAsset(
            makeAsset(mediaId_, rootId, sourceId)));

        const auto sequence = draft.addSequence("Timeline");
        ASSERT_TRUE(sequence);
        sequenceId_ = sequence.value();

        auto track = makeTrack("Video 1", TrackType::Video, 0);
        trackId_ = track.id();
        ASSERT_TRUE(
            draft.findSequence(sequenceId_)->addTrack(std::move(track)));

        ASSERT_TRUE(session_->replaceProject(std::move(draft)));
        ASSERT_TRUE(session_->save());
        ASSERT_FALSE(session_->isModified());

        editOperations_ = std::make_unique<EditOperations>(*session_);
    }

    void seedClip(const project::Clip &clip)
    {
        project::ProjectDocument draft = *session_->project();
        project::Sequence *sequence = draft.findSequence(sequenceId_);
        ASSERT_NE(sequence, nullptr);
        project::Track *track = sequence->findTrack(trackId_);
        ASSERT_NE(track, nullptr);
        ASSERT_TRUE(track->addClip(clip));
        ASSERT_TRUE(session_->replaceProject(std::move(draft)));
        ASSERT_TRUE(session_->save());
        ASSERT_FALSE(session_->isModified());
    }

    TemporaryDirectory directory_{"keymist-application-edit-operations"};
    project::WallClockTime now_;
    std::unique_ptr<ProjectSession> session_;
    std::unique_ptr<EditOperations> editOperations_;
    SequenceId sequenceId_;
    TrackId trackId_;
    MediaId mediaId_{makeMediaId()};
};

TEST_F(EditOperationsTest, RejectsEditWithoutActiveProject)
{
    ProjectSession emptySession(Version{0, 1, 0},
                                []() { return wallClock(1); });
    EditOperations service(emptySession);

    const auto result = service.addClip(
        SequenceId{}, TrackId{}, MediaId{}, ClipType::Video,
        TimeValue::fromTicks(1000),
        TimeRange::fromBounds(TimeValue::fromTicks(0),
                              TimeValue::fromTicks(500))
            .value());
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::ResourceUnavailable);
}

TEST_F(EditOperationsTest, AddClipModifiesProjectAndReturnsOperation)
{
    const auto result = editOperations_->addClip(
        sequenceId_, trackId_, mediaId_, ClipType::Video,
        TimeValue::fromTicks(1000),
        TimeRange::fromBounds(TimeValue::fromTicks(0),
                              TimeValue::fromTicks(500))
            .value(),
        "Clip 1");

    ASSERT_TRUE(result) << result.error().format();
    EXPECT_TRUE(session_->isModified());

    const auto &operation = result.value();
    EXPECT_EQ(operation.type, project::edit::EditOpType::AddClip);

    const auto &forward =
        std::get<project::edit::AddClipData>(operation.forward);
    EXPECT_EQ(forward.timelineStart.ticks(), std::int64_t{1000});
    EXPECT_TRUE(forward.clipId.isValid());

    const auto &inverse =
        std::get<project::edit::RemoveClipData>(operation.inverse);
    EXPECT_EQ(inverse.clipId, forward.clipId);

    const project::ProjectDocument *project = session_->project();
    ASSERT_NE(project, nullptr);
    const project::Sequence *sequence = project->findSequence(sequenceId_);
    ASSERT_NE(sequence, nullptr);
    const project::Track *track = sequence->findTrack(trackId_);
    ASSERT_NE(track, nullptr);
    ASSERT_NE(track->findClip(inverse.clipId), nullptr);
}

TEST_F(EditOperationsTest, RemoveClipModifiesProjectAndReturnsOperation)
{
    const auto clip = makeClip(mediaId_, 1000, 0, 500, "Removable");
    ASSERT_TRUE(clip.isValid());
    seedClip(clip);

    const auto result = editOperations_->removeClip(sequenceId_, clip.id());

    ASSERT_TRUE(result) << result.error().format();
    EXPECT_TRUE(session_->isModified());

    const auto &operation = result.value();
    EXPECT_EQ(operation.type, project::edit::EditOpType::RemoveClip);

    const auto &forward =
        std::get<project::edit::RemoveClipData>(operation.forward);
    EXPECT_EQ(forward.clipId, clip.id());

    const auto &inverse =
        std::get<project::edit::AddClipData>(operation.inverse);
    EXPECT_EQ(inverse.clipId, clip.id());
    EXPECT_EQ(inverse.timelineStart.ticks(), std::int64_t{1000});
    EXPECT_EQ(inverse.sourceRange.start().ticks(), std::int64_t{0});
    EXPECT_EQ(inverse.sourceRange.end().ticks(), std::int64_t{500});
    EXPECT_EQ(inverse.name, "Removable");

    const project::ProjectDocument *after = session_->project();
    ASSERT_NE(after, nullptr);
    const project::Sequence *afterSequence = after->findSequence(sequenceId_);
    ASSERT_NE(afterSequence, nullptr);
    const project::Track *afterTrack = afterSequence->findTrack(trackId_);
    ASSERT_NE(afterTrack, nullptr);
    EXPECT_EQ(afterTrack->findClip(clip.id()), nullptr);
}

TEST_F(EditOperationsTest, MoveClipUpdatesTimelineStart)
{
    const auto clip = makeClip(mediaId_, 1000, 0, 500);
    ASSERT_TRUE(clip.isValid());
    seedClip(clip);

    const auto result = editOperations_->moveClip(
        sequenceId_, clip.id(), TimeValue::fromTicks(3000));

    ASSERT_TRUE(result) << result.error().format();

    const auto &operation = result.value();
    EXPECT_EQ(operation.type, project::edit::EditOpType::MoveClip);

    const auto &forward =
        std::get<project::edit::MoveClipData>(operation.forward);
    EXPECT_EQ(forward.from.ticks(), std::int64_t{1000});
    EXPECT_EQ(forward.to.ticks(), std::int64_t{3000});

    const auto &inverse =
        std::get<project::edit::MoveClipData>(operation.inverse);
    EXPECT_EQ(inverse.from.ticks(), std::int64_t{3000});
    EXPECT_EQ(inverse.to.ticks(), std::int64_t{1000});

    const project::ProjectDocument *after = session_->project();
    ASSERT_NE(after, nullptr);
    const project::Sequence *afterSequence = after->findSequence(sequenceId_);
    ASSERT_NE(afterSequence, nullptr);
    const project::Track *afterTrack = afterSequence->findTrack(trackId_);
    ASSERT_NE(afterTrack, nullptr);
    const project::Clip *moved = afterTrack->findClip(clip.id());
    ASSERT_NE(moved, nullptr);
    EXPECT_EQ(moved->timelineStart().ticks(), std::int64_t{3000});
}

TEST_F(EditOperationsTest, TrimClipUpdatesSourceRange)
{
    const auto clip = makeClip(mediaId_, 1000, 0, 500);
    ASSERT_TRUE(clip.isValid());
    seedClip(clip);

    const auto newRange =
        TimeRange::fromBounds(TimeValue::fromTicks(100),
                              TimeValue::fromTicks(400))
            .value();

    const auto result =
        editOperations_->trimClip(sequenceId_, clip.id(), newRange);

    ASSERT_TRUE(result) << result.error().format();

    const auto &operation = result.value();
    EXPECT_EQ(operation.type, project::edit::EditOpType::TrimClip);

    const auto &forward =
        std::get<project::edit::TrimClipData>(operation.forward);
    EXPECT_EQ(forward.from.start().ticks(), std::int64_t{0});
    EXPECT_EQ(forward.from.end().ticks(), std::int64_t{500});
    EXPECT_EQ(forward.to.start().ticks(), std::int64_t{100});
    EXPECT_EQ(forward.to.end().ticks(), std::int64_t{400});

    const project::ProjectDocument *after = session_->project();
    ASSERT_NE(after, nullptr);
    const project::Sequence *afterSequence = after->findSequence(sequenceId_);
    ASSERT_NE(afterSequence, nullptr);
    const project::Track *afterTrack = afterSequence->findTrack(trackId_);
    ASSERT_NE(afterTrack, nullptr);
    const project::Clip *trimmed = afterTrack->findClip(clip.id());
    ASSERT_NE(trimmed, nullptr);
    EXPECT_EQ(trimmed->sourceRange().start().ticks(), std::int64_t{100});
    EXPECT_EQ(trimmed->sourceRange().end().ticks(), std::int64_t{400});
}

TEST_F(EditOperationsTest, RejectsEditWithUnknownSequence)
{
    const auto result = editOperations_->addClip(
        SequenceId{}, trackId_, mediaId_, ClipType::Video,
        TimeValue::fromTicks(1000),
        TimeRange::fromBounds(TimeValue::fromTicks(0),
                              TimeValue::fromTicks(500))
            .value());
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST_F(EditOperationsTest, RejectsMoveClipWithUnknownClip)
{
    const auto result = editOperations_->moveClip(
        sequenceId_, ClipId{}, TimeValue::fromTicks(3000));
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST_F(EditOperationsTest, RejectsRemoveClipWithUnknownClip)
{
    const auto result = editOperations_->removeClip(sequenceId_, ClipId{});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST_F(EditOperationsTest, FailedPublicationLeavesSessionUnchanged)
{
    const auto clip = makeClip(mediaId_, 1000, 0, 500, "First");
    ASSERT_TRUE(clip.isValid());
    seedClip(clip);

    // A start near the int64 maximum overflows when the 500-tick duration is
    // added. Domain edit accepts the non-negative start and validation rejects
    // the candidate document at publication time.
    const auto result = editOperations_->moveClip(
        sequenceId_, clip.id(),
        TimeValue::fromTicks(std::numeric_limits<std::int64_t>::max()));
    ASSERT_FALSE(result);

    const project::ProjectDocument *project = session_->project();
    ASSERT_NE(project, nullptr);
    const project::Sequence *sequence = project->findSequence(sequenceId_);
    ASSERT_NE(sequence, nullptr);
    const project::Track *track = sequence->findTrack(trackId_);
    ASSERT_NE(track, nullptr);
    const project::Clip *unchanged = track->findClip(clip.id());
    ASSERT_NE(unchanged, nullptr);
    EXPECT_EQ(unchanged->timelineStart().ticks(), std::int64_t{1000});
    EXPECT_FALSE(session_->isModified());
}

TEST_F(EditOperationsTest, ApplyForwardAndInverseAreRoundTripSafe)
{
    const auto addResult = editOperations_->addClip(
        sequenceId_, trackId_, mediaId_, ClipType::Video,
        TimeValue::fromTicks(1000),
        TimeRange::fromBounds(TimeValue::fromTicks(0),
                              TimeValue::fromTicks(500))
            .value(),
        "Round Trip Clip");
    ASSERT_TRUE(addResult) << addResult.error().format();

    const project::edit::EditOperation &operation = addResult.value();
    const auto &inverse =
        std::get<project::edit::RemoveClipData>(operation.inverse);

    // Undo: apply the inverse.
    const auto undoResult = editOperations_->applyInverse(operation);
    ASSERT_TRUE(undoResult) << undoResult.error().format();

    const project::ProjectDocument *afterUndo = session_->project();
    ASSERT_NE(afterUndo, nullptr);
    const project::Sequence *undoSequence =
        afterUndo->findSequence(sequenceId_);
    ASSERT_NE(undoSequence, nullptr);
    const project::Track *undoTrack = undoSequence->findTrack(trackId_);
    ASSERT_NE(undoTrack, nullptr);
    EXPECT_EQ(undoTrack->findClip(inverse.clipId), nullptr);

    // Redo: apply the forward and preserve the clip identity.
    const auto redoResult = editOperations_->applyForward(operation);
    ASSERT_TRUE(redoResult) << redoResult.error().format();

    const project::ProjectDocument *afterRedo = session_->project();
    ASSERT_NE(afterRedo, nullptr);
    const project::Sequence *redoSequence =
        afterRedo->findSequence(sequenceId_);
    ASSERT_NE(redoSequence, nullptr);
    const project::Track *redoTrack = redoSequence->findTrack(trackId_);
    ASSERT_NE(redoTrack, nullptr);
    const project::Clip *restored = redoTrack->findClip(inverse.clipId);
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->timelineStart().ticks(), std::int64_t{1000});
    EXPECT_EQ(restored->name(), "Round Trip Clip");
}

} // namespace
} // namespace keymist::application
