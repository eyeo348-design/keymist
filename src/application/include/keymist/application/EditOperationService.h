#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/ProjectTypes.h"
#include "keymist/project/edit/EditOperations.h"

#include <optional>
#include <string>
#include <variant>

namespace keymist::application
{

class ProjectSession;

// Application-level edit operations. Each operation copies the active project
// document, mutates it through the project domain layer, validates it, and
// publishes it through ProjectSession::replaceProject(). The returned
// EditOperation carries both forward (redo) and inverse (undo) parameters, so
// UndoHistory can record and replay operations without re-reading project
// state.
//
// All operations run on the session's owning thread. EditOperations borrows
// the session and never retains references to project, sequence, track, or
// clip values beyond a single call.
class EditOperations final
{
public:
    explicit EditOperations(ProjectSession &session) noexcept;

    EditOperations(const EditOperations &) = delete;
    EditOperations &operator=(const EditOperations &) = delete;
    EditOperations(EditOperations &&) = delete;
    EditOperations &operator=(EditOperations &&) = delete;
    ~EditOperations() = default;

    // Adds a clip to a track on the active sequence. Returns an EditOperation
    // whose inverse removes the clip. Fails when no project is open, the
    // sequence or track is unknown, the media is invalid, or the clip type is
    // incompatible with the track.
    [[nodiscard]] core::errors::Result<project::edit::EditOperation>
    addClip(core::types::SequenceId sequenceId,
            core::types::TrackId trackId,
            core::types::MediaId mediaId,
            project::ClipType clipType,
            core::types::TimeValue timelineStart,
            core::types::TimeRange sourceRange,
            std::string name = {},
            std::optional<core::types::LinkGroupId> linkGroup = std::nullopt);

    // Removes a clip from its track on the active sequence. Returns an
    // EditOperation whose inverse re-adds the clip with its full prior state.
    // Fails when no project is open or the sequence/track/clip is unknown.
    [[nodiscard]] core::errors::Result<project::edit::EditOperation>
    removeClip(core::types::SequenceId sequenceId,
               core::types::ClipId clipId);

    // Moves a clip to a new timeline start on the active sequence. Returns an
    // EditOperation whose inverse restores the previous timeline start. Fails
    // when no project is open or the sequence/clip is unknown.
    [[nodiscard]] core::errors::Result<project::edit::EditOperation>
    moveClip(core::types::SequenceId sequenceId,
             core::types::ClipId clipId,
             core::types::TimeValue newTimelineStart);

    // Trims a clip's source range on the active sequence. Returns an
    // EditOperation whose inverse restores the previous source range. Fails
    // when no project is open or the sequence/clip is unknown.
    [[nodiscard]] core::errors::Result<project::edit::EditOperation>
    trimClip(core::types::SequenceId sequenceId,
             core::types::ClipId clipId,
             core::types::TimeRange newSourceRange);

    // Re-applies the forward parameters of a previously recorded operation.
    // Used by UndoHistory for redo. Fails when no project is open or the
    // referenced objects no longer exist.
    [[nodiscard]] core::errors::Result<void>
    applyForward(const project::edit::EditOperation &operation);

    // Applies the inverse parameters of a previously recorded operation.
    // Used by UndoHistory for undo. Fails when no project is open or the
    // referenced objects no longer exist.
    [[nodiscard]] core::errors::Result<void>
    applyInverse(const project::edit::EditOperation &operation);

private:
    using EditData =
        std::variant<project::edit::AddClipData, project::edit::RemoveClipData,
                     project::edit::MoveClipData, project::edit::TrimClipData>;

    [[nodiscard]] core::errors::Result<project::ProjectDocument>
    candidateDocument() const;

    [[nodiscard]] core::errors::Result<void>
    publish(project::ProjectDocument candidate) const;

    // Applies one set of operation parameters (forward or inverse) to a fresh
    // copy of the active document and publishes the validated result.
    [[nodiscard]] core::errors::Result<void>
    applyData(const EditData &data) const;

    ProjectSession &session_;
};

} // namespace keymist::application
