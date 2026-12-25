#include "ApplicationTestSupport.h"

#include "../project/ProjectTestSupport.h"
#include "TemporaryDirectory.h"

#include "keymist/application/EditOperationService.h"
#include "keymist/application/ProjectSession.h"
#include "keymist/application/UndoHistory.h"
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
#include <memory>
#include <string>
#include <utility>

namespace keymist::application
{
namespace
{

using core::errors::ErrorCode;
using core::types::ClipId;
using core::types::MarkerId;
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
using project::test_support::makeLinkGroupId;
using project::test_support::makeMarker;
using project::test_support::makeMediaId;
using project::test_support::makeMediaSource;
using project::test_support::makeMediaSourceId;
using project::test_support::makeTrack;
using test::TemporaryDirectory;
using test_support::wallClock;

class UndoHistoryTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        now_ = wallClock(1700000000);
        session_ = std::make_unique<ProjectSession>(
            Version{0, 1, 0}, [this]() { return now_; });
        ASSERT_TRUE(session_->createNew("Undo Project"));
        ASSERT_TRUE(session_->saveAs(directory_.path() / "undo.keymist"));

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
        history_ = std::make_unique<UndoHistory>(10);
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

    TemporaryDirectory directory_{"keymist-application-undo-history"};
    project::WallClockTime now_;
    std::unique_ptr<ProjectSession> session_;
    std::unique_ptr<EditOperations> editOperations_;
    std::unique_ptr<UndoHistory> history_;
    SequenceId sequenceId_;
    TrackId trackId_;
    MediaId mediaId_{makeMediaId()};

    // Adds a clip through EditOperations and records it in the supplied
    // history. Returns the generated clip identity.
    ClipId addAndRecordClip(UndoHistory &history,
                            std::int64_t timelineStartTicks)
    {
        const auto result = editOperations_->addClip(
            sequenceId_, trackId_, mediaId_, ClipType::Video,
            TimeValue::fromTicks(timelineStartTicks),
            TimeRange::fromBounds(TimeValue::fromTicks(0),
                                  TimeValue::fromTicks(500))
                .value(),
            "History Clip");
        EXPECT_TRUE(result) << result.error().format();
        if (!result)
        {
            return ClipId{};
        }

        const auto &operation = result.value();
        const auto &inverse =
            std::get<project::edit::RemoveClipData>(operation.inverse);
        const ClipId clipId = inverse.clipId;

        history.record(sequenceId_, operation);
        return clipId;
    }

    const project::Track *currentTrack() const
    {
        const project::ProjectDocument *project = session_->project();
        EXPECT_NE(project, nullptr);
        if (project == nullptr)
        {
            return nullptr;
        }
        const project::Sequence *sequence = project->findSequence(sequenceId_);
        EXPECT_NE(sequence, nullptr);
        if (sequence == nullptr)
        {
            return nullptr;
        }
        return sequence->findTrack(trackId_);
    }
};

TEST_F(UndoHistoryTest, StartsEmpty)
{
    EXPECT_FALSE(history_->canUndo());
    EXPECT_FALSE(history_->canRedo());
    EXPECT_EQ(history_->size(), 0u);
    EXPECT_EQ(history_->position(), 0u);
}

TEST_F(UndoHistoryTest, CanUndoAfterRecording)
{
    const ClipId clipId = addAndRecordClip(*history_, 1000);
    ASSERT_TRUE(clipId.isValid());

    EXPECT_TRUE(history_->canUndo());
    EXPECT_FALSE(history_->canRedo());
    EXPECT_EQ(history_->size(), 1u);
    EXPECT_EQ(history_->position(), 1u);

    const auto undoResult = history_->undo(*editOperations_);
    ASSERT_TRUE(undoResult) << undoResult.error().format();

    EXPECT_FALSE(history_->canUndo());
    EXPECT_TRUE(history_->canRedo());
    EXPECT_EQ(history_->position(), 0u);

    const project::Track *track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_EQ(track->findClip(clipId), nullptr);
}

TEST_F(UndoHistoryTest, CanRedoAfterUndo)
{
    const ClipId clipId = addAndRecordClip(*history_, 1000);

    ASSERT_TRUE(history_->undo(*editOperations_));
    EXPECT_TRUE(history_->canRedo());

    const auto redoResult = history_->redo(*editOperations_);
    ASSERT_TRUE(redoResult) << redoResult.error().format();

    EXPECT_TRUE(history_->canUndo());
    EXPECT_FALSE(history_->canRedo());
    EXPECT_EQ(history_->position(), 1u);

    const project::Track *track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_NE(track->findClip(clipId), nullptr);
}

TEST_F(UndoHistoryTest, NewOperationDiscardsRedoableFuture)
{
    const ClipId clipId1 = addAndRecordClip(*history_, 1000);
    ASSERT_TRUE(history_->undo(*editOperations_));
    EXPECT_TRUE(history_->canRedo());

    const ClipId clipId2 = addAndRecordClip(*history_, 3000);
    EXPECT_FALSE(history_->canRedo());
    EXPECT_TRUE(history_->canUndo());
    EXPECT_EQ(history_->size(), 1u);
    EXPECT_EQ(history_->position(), 1u);

    // Undoing the new operation removes it; the discarded clip stays undone.
    ASSERT_TRUE(history_->undo(*editOperations_));
    EXPECT_FALSE(history_->canUndo());
    EXPECT_TRUE(history_->canRedo());

    const project::Track *track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_EQ(track->findClip(clipId1), nullptr);
    EXPECT_EQ(track->findClip(clipId2), nullptr);
}

TEST_F(UndoHistoryTest, UndoOnEmptyHistoryFails)
{
    const auto result = history_->undo(*editOperations_);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_EQ(history_->position(), 0u);
}

TEST_F(UndoHistoryTest, RedoOnEmptyHistoryFails)
{
    const auto result = history_->redo(*editOperations_);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_EQ(history_->position(), 0u);
}

TEST_F(UndoHistoryTest, ClearResetsHistory)
{
    addAndRecordClip(*history_, 1000);
    addAndRecordClip(*history_, 3000);

    EXPECT_TRUE(history_->canUndo());
    history_->clear();

    EXPECT_FALSE(history_->canUndo());
    EXPECT_FALSE(history_->canRedo());
    EXPECT_EQ(history_->size(), 0u);
    EXPECT_EQ(history_->position(), 0u);
}

TEST_F(UndoHistoryTest, RespectsMaxEntries)
{
    UndoHistory smallHistory(2);

    const ClipId first = addAndRecordClip(smallHistory, 1000);
    const ClipId second = addAndRecordClip(smallHistory, 2000);
    const ClipId third = addAndRecordClip(smallHistory, 3000);
    ASSERT_TRUE(first.isValid());
    ASSERT_TRUE(second.isValid());
    ASSERT_TRUE(third.isValid());

    // Only the two most recent entries remain; the first was evicted.
    EXPECT_EQ(smallHistory.size(), 2u);
    EXPECT_EQ(smallHistory.position(), 2u);
    EXPECT_TRUE(smallHistory.canUndo());
    EXPECT_FALSE(smallHistory.canRedo());

    // Undo both remaining entries. The evicted first clip is not removed.
    ASSERT_TRUE(smallHistory.undo(*editOperations_));
    ASSERT_TRUE(smallHistory.undo(*editOperations_));
    EXPECT_FALSE(smallHistory.canUndo());
    EXPECT_EQ(smallHistory.position(), 0u);

    const project::Track *track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_NE(track->findClip(first), nullptr);
    EXPECT_EQ(track->findClip(second), nullptr);
    EXPECT_EQ(track->findClip(third), nullptr);
}

TEST_F(UndoHistoryTest, FailedReplayLeavesHistoryAndProjectUnchanged)
{
    const ClipId clipId = addAndRecordClip(*history_, 1000);
    ASSERT_TRUE(clipId.isValid());

    // A second EditOperations with no active project fails every replay
    // before mutating anything.
    ProjectSession emptySession(Version{0, 1, 0},
                                []() { return wallClock(1); });
    EditOperations noProjectEdits(emptySession);

    const auto failedUndo = history_->undo(noProjectEdits);
    ASSERT_FALSE(failedUndo);
    EXPECT_EQ(failedUndo.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_TRUE(history_->canUndo());
    EXPECT_EQ(history_->position(), 1u);

    const project::Track *track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_NE(track->findClip(clipId), nullptr);

    ASSERT_TRUE(history_->undo(*editOperations_));
    EXPECT_EQ(history_->position(), 0u);
    EXPECT_TRUE(history_->canRedo());

    const auto failedRedo = history_->redo(noProjectEdits);
    ASSERT_FALSE(failedRedo);
    EXPECT_EQ(failedRedo.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_TRUE(history_->canRedo());
    EXPECT_EQ(history_->position(), 0u);

    track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_EQ(track->findClip(clipId), nullptr);

    ASSERT_TRUE(history_->redo(*editOperations_));
    EXPECT_EQ(history_->position(), 1u);
    track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_NE(track->findClip(clipId), nullptr);
}

TEST_F(UndoHistoryTest, UndoRemoveRestoresOriginalClipIdentityAndState)
{
    const auto linkGroupId = makeLinkGroupId();
    project::Clip clip = makeClip(mediaId_, 1000, 0, 500,
                                  "Keep My Identity", ClipType::Video,
                                  linkGroupId);
    ASSERT_TRUE(clip.isValid());

    const auto withMarker = clip.withAddedMarker(makeMarker("Intro", 100));
    ASSERT_TRUE(withMarker) << withMarker.error().format();
    clip = withMarker.value().withEnabled(false);
    ASSERT_TRUE(clip.isValid());
    const MarkerId markerId = clip.markers().front().id();

    seedClip(clip);

    const auto removeResult =
        editOperations_->removeClip(sequenceId_, clip.id());
    ASSERT_TRUE(removeResult) << removeResult.error().format();
    history_->record(sequenceId_, removeResult.value());

    const project::Track *track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_EQ(track->findClip(clip.id()), nullptr);

    // Undo the remove: the clip returns with the same identity and state.
    const auto undoResult = history_->undo(*editOperations_);
    ASSERT_TRUE(undoResult) << undoResult.error().format();

    track = currentTrack();
    ASSERT_NE(track, nullptr);
    const project::Clip *restored = track->findClip(clip.id());
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->timelineStart().ticks(), std::int64_t{1000});
    EXPECT_EQ(restored->sourceRange().start().ticks(), std::int64_t{0});
    EXPECT_EQ(restored->sourceRange().end().ticks(), std::int64_t{500});
    EXPECT_EQ(restored->name(), "Keep My Identity");
    ASSERT_TRUE(restored->linkGroup().has_value());
    EXPECT_EQ(*restored->linkGroup(), linkGroupId);
    EXPECT_FALSE(restored->isEnabled());
    ASSERT_EQ(restored->markers().size(), 1u);
    EXPECT_EQ(restored->markers().front().id(), markerId);
    EXPECT_EQ(restored->markers().front().name(), "Intro");
    EXPECT_EQ(restored->markers().front().position().ticks(),
              std::int64_t{100});

    // Redo the remove.
    const auto redoResult = history_->redo(*editOperations_);
    ASSERT_TRUE(redoResult) << redoResult.error().format();
    track = currentTrack();
    ASSERT_NE(track, nullptr);
    EXPECT_EQ(track->findClip(clip.id()), nullptr);
}

} // namespace
} // namespace keymist::application
