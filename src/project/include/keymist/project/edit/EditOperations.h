#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/Marker.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectTypes.h"

#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace keymist::project::edit
{

// Type of edit operation. Every operation records both the forward parameters
// (sufficient to re-apply it) and the inverse parameters (sufficient to
// reverse it), so a single value can drive both undo and redo without
// re-reading potentially mutated project state.
enum class EditOpType : int
{
    AddClip,
    RemoveClip,
    MoveClip,
    TrimClip,
};

// Parameters to add a clip to a track. The inverse of an add is a remove
// that restores the project to its pre-add state using the same clip
// identity and full clip data.
struct AddClipData
{
    core::types::SequenceId sequenceId;
    core::types::TrackId trackId;
    // Optional on initial add; filled with the generated identity before the
    // operation is returned so redo re-adds the same clip identity. The
    // inverse of a remove always supplies the original identity.
    core::types::ClipId clipId;
    core::types::MediaId mediaId;
    ClipType clipType;
    core::types::TimeValue timelineStart;
    core::types::TimeRange sourceRange;
    std::string name;
    std::optional<core::types::LinkGroupId> linkGroup;
    std::vector<project::Marker> markers;
    bool enabled = true;
};

// Parameters to remove a clip from a track. Carries the complete clip state
// so the inverse (re-add) can restore the clip exactly as it was, including
// its timeline position, source range, name, link group, and markers.
struct RemoveClipData
{
    core::types::SequenceId sequenceId;
    core::types::TrackId trackId;
    core::types::ClipId clipId;
    core::types::MediaId mediaId;
    ClipType clipType;
    core::types::TimeValue timelineStart;
    core::types::TimeRange sourceRange;
    std::string name;
    std::optional<core::types::LinkGroupId> linkGroup;
    std::vector<project::Marker> markers;
    bool enabled = true;
};

// Parameters to move a clip along the timeline. The inverse swaps `from` and
// `to`, restoring the clip's previous timeline position.
struct MoveClipData
{
    core::types::SequenceId sequenceId;
    core::types::ClipId clipId;
    core::types::TimeValue from;
    core::types::TimeValue to;
};

// Parameters to trim a clip's source range. The inverse swaps `from` and
// `to`, restoring the clip's previous source range.
struct TrimClipData
{
    core::types::SequenceId sequenceId;
    core::types::ClipId clipId;
    core::types::TimeRange from;
    core::types::TimeRange to;
};

// One recorded edit operation. `forward` holds the parameters to re-apply
// the operation; `inverse` holds the parameters to reverse it. Applying
// forward then inverse (or inverse then forward) restores the previous state
// for every operation type.
struct EditOperation
{
    EditOpType type;
    std::variant<AddClipData, RemoveClipData, MoveClipData, TrimClipData>
        forward;
    std::variant<AddClipData, RemoveClipData, MoveClipData, TrimClipData>
        inverse;
};

// Edit operations on a project document. Each operation records both forward
// (redo) and inverse (undo) parameters so a single value can drive both
// directions without re-reading potentially mutated project state.
//
// All operations take a ProjectDocument reference and return an EditOperation
// describing what was done and how to reverse it. The caller is responsible
// for publishing the mutated document through ProjectSession::replaceProject().
[[nodiscard]] core::errors::Result<EditOperation>
addClip(ProjectDocument &document, const AddClipData &data);

[[nodiscard]] core::errors::Result<EditOperation>
removeClip(ProjectDocument &document, const RemoveClipData &data);

[[nodiscard]] core::errors::Result<EditOperation>
moveClip(ProjectDocument &document, const MoveClipData &data);

[[nodiscard]] core::errors::Result<EditOperation>
trimClip(ProjectDocument &document, const TrimClipData &data);

} // namespace keymist::project::edit
