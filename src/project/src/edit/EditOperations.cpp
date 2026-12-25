#include "keymist/project/edit/EditOperations.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/project/Clip.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/Sequence.h"
#include "keymist/project/Track.h"

#include "../ProjectError.h"

#include <utility>

namespace keymist::project::edit
{

namespace
{

[[nodiscard]] core::errors::Result<Sequence *>
findSequence(ProjectDocument &document, const core::types::SequenceId &sequenceId)
{
    if (!sequenceId.isValid())
    {
        return core::errors::Result<Sequence *>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid sequence identity",
                                 "sequence identity must not be Nil"));
    }

    Sequence *sequence = document.findSequence(sequenceId);

    if (sequence == nullptr)
    {
        return core::errors::Result<Sequence *>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Unknown sequence",
                                 "no sequence with this identity exists in the "
                                 "project"));
    }

    return core::errors::Result<Sequence *>::success(sequence);
}

[[nodiscard]] core::errors::Result<Track *>
findTrack(Sequence &sequence, const core::types::TrackId &trackId)
{
    if (!trackId.isValid())
    {
        return core::errors::Result<Track *>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid track identity",
                                 "track identity must not be Nil"));
    }

    Track *track = sequence.findTrack(trackId);

    if (track == nullptr)
    {
        return core::errors::Result<Track *>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Unknown track",
                                 "no track with this identity exists in the "
                                 "sequence"));
    }

    return core::errors::Result<Track *>::success(track);
}

// Captures the complete, reversible state of a clip so it can be re-added
// exactly as it was.
RemoveClipData captureClipData(const core::types::SequenceId &sequenceId,
                               const Track &track, const Clip &clip)
{
    RemoveClipData data;
    data.sequenceId = sequenceId;
    data.trackId = track.id();
    data.clipId = clip.id();
    data.mediaId = clip.mediaId();
    data.clipType = clip.type();
    data.timelineStart = clip.timelineStart();
    data.sourceRange = clip.sourceRange();
    data.name = clip.name();
    data.linkGroup = clip.linkGroup();
    data.markers = clip.markers();
    data.enabled = clip.isEnabled();
    return data;
}

} // namespace

[[nodiscard]] core::errors::Result<EditOperation>
addClip(ProjectDocument &document, const AddClipData &data)
{
    if (!data.mediaId.isValid())
    {
        return core::errors::Result<EditOperation>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media identity",
                                 "media identity must not be Nil"));
    }

    if (!isKnownClipType(data.clipType))
    {
        return core::errors::Result<EditOperation>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid clip type",
                                 "clip type is unknown"));
    }

    auto sequenceResult = findSequence(document, data.sequenceId);
    if (!sequenceResult)
    {
        return core::errors::Result<EditOperation>::failure(
            sequenceResult.error());
    }
    Sequence *sequence = sequenceResult.value();

    auto trackResult = findTrack(*sequence, data.trackId);
    if (!trackResult)
    {
        return core::errors::Result<EditOperation>::failure(
            trackResult.error());
    }
    Track *track = trackResult.value();

    const auto clipResult =
        data.clipId.isValid()
            ? Clip::create(data.clipId, data.mediaId, data.clipType,
                           data.timelineStart, data.sourceRange, data.name,
                           data.linkGroup)
            : Clip::create(data.mediaId, data.clipType, data.timelineStart,
                           data.sourceRange, data.name, data.linkGroup);

    if (!clipResult)
    {
        return core::errors::Result<EditOperation>::failure(
            clipResult.error().withContext("adding clip to track"));
    }

    Clip clip = clipResult.value();

    for (const Marker &marker : data.markers)
    {
        const auto withMarker = clip.withAddedMarker(marker);

        if (!withMarker)
        {
            return core::errors::Result<EditOperation>::failure(
                withMarker.error().withContext("adding clip to track"));
        }

        clip = withMarker.value();
    }

    clip = clip.withEnabled(data.enabled);
    const core::types::ClipId usedClipId = clip.id();

    const auto added = track->addClip(std::move(clip));

    if (!added)
    {
        return core::errors::Result<EditOperation>::failure(
            added.error().withContext("adding clip to track"));
    }

    const Clip *newestClip = track->findClip(usedClipId);

    if (newestClip == nullptr)
    {
        return core::errors::Result<EditOperation>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Clip not found after insertion",
                                 "the newly added clip could not be located on "
                                 "the track"));
    }

    RemoveClipData inverseData =
        captureClipData(data.sequenceId, *track, *newestClip);

    AddClipData forwardData = data;
    forwardData.clipId = usedClipId;

    EditOperation operation;
    operation.type = EditOpType::AddClip;
    operation.forward = std::move(forwardData);
    operation.inverse = std::move(inverseData);

    return core::errors::Result<EditOperation>::success(std::move(operation));
}

[[nodiscard]] core::errors::Result<EditOperation>
removeClip(ProjectDocument &document, const RemoveClipData &data)
{
    auto sequenceResult = findSequence(document, data.sequenceId);
    if (!sequenceResult)
    {
        return core::errors::Result<EditOperation>::failure(
            sequenceResult.error());
    }
    Sequence *sequence = sequenceResult.value();

    auto trackResult = findTrack(*sequence, data.trackId);
    if (!trackResult)
    {
        return core::errors::Result<EditOperation>::failure(
            trackResult.error());
    }
    Track *track = trackResult.value();

    if (!data.clipId.isValid())
    {
        return core::errors::Result<EditOperation>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid clip identity",
                                 "clip identity must not be Nil"));
    }

    const Clip *clip = track->findClip(data.clipId);

    if (clip == nullptr)
    {
        return core::errors::Result<EditOperation>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Unknown clip",
                                 "no clip with this identity exists on the "
                                 "track"));
    }

    RemoveClipData forwardData = captureClipData(data.sequenceId, *track, *clip);

    const auto removed = track->removeClip(data.clipId);

    if (!removed)
    {
        return core::errors::Result<EditOperation>::failure(
            removed.error().withContext("removing clip from track"));
    }

    AddClipData inverseData;
    inverseData.sequenceId = data.sequenceId;
    inverseData.trackId = data.trackId;
    inverseData.clipId = data.clipId;
    inverseData.mediaId = forwardData.mediaId;
    inverseData.clipType = forwardData.clipType;
    inverseData.timelineStart = forwardData.timelineStart;
    inverseData.sourceRange = forwardData.sourceRange;
    inverseData.name = forwardData.name;
    inverseData.linkGroup = forwardData.linkGroup;
    inverseData.markers = forwardData.markers;
    inverseData.enabled = forwardData.enabled;

    EditOperation operation;
    operation.type = EditOpType::RemoveClip;
    operation.forward = std::move(forwardData);
    operation.inverse = std::move(inverseData);

    return core::errors::Result<EditOperation>::success(std::move(operation));
}

[[nodiscard]] core::errors::Result<EditOperation>
moveClip(ProjectDocument &document, const MoveClipData &data)
{
    auto sequenceResult = findSequence(document, data.sequenceId);
    if (!sequenceResult)
    {
        return core::errors::Result<EditOperation>::failure(
            sequenceResult.error());
    }
    Sequence *sequence = sequenceResult.value();

    // Find the clip across all tracks in the sequence.
    Clip *targetClip = nullptr;
    Track *targetTrack = nullptr;
    core::types::TimeValue previousStart{};

    for (Track &track : sequence->tracks())
    {
        Clip *clip = track.findClip(data.clipId);

        if (clip != nullptr)
        {
            targetClip = clip;
            targetTrack = &track;
            previousStart = clip->timelineStart();
            break;
        }
    }

    if (targetClip == nullptr || targetTrack == nullptr)
    {
        return core::errors::Result<EditOperation>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Unknown clip",
                                 "no clip with this identity exists in the "
                                 "sequence"));
    }

    const auto modified =
        targetClip->withTimelineStart(data.to);

    if (!modified)
    {
        return core::errors::Result<EditOperation>::failure(
            modified.error().withContext("moving clip"));
    }

    const auto replaced =
        targetTrack->replaceClip(data.clipId, std::move(modified.value()));

    if (!replaced)
    {
        return core::errors::Result<EditOperation>::failure(
            replaced.error().withContext("moving clip"));
    }

    EditOperation operation;
    operation.type = EditOpType::MoveClip;
    MoveClipData forward;
    forward.sequenceId = data.sequenceId;
    forward.clipId = data.clipId;
    forward.from = previousStart;
    forward.to = data.to;
    MoveClipData inverse;
    inverse.sequenceId = data.sequenceId;
    inverse.clipId = data.clipId;
    inverse.from = data.to;
    inverse.to = previousStart;
    operation.forward = std::move(forward);
    operation.inverse = std::move(inverse);

    return core::errors::Result<EditOperation>::success(std::move(operation));
}

[[nodiscard]] core::errors::Result<EditOperation>
trimClip(ProjectDocument &document, const TrimClipData &data)
{
    auto sequenceResult = findSequence(document, data.sequenceId);
    if (!sequenceResult)
    {
        return core::errors::Result<EditOperation>::failure(
            sequenceResult.error());
    }
    Sequence *sequence = sequenceResult.value();

    // Find the clip across all tracks in the sequence.
    Clip *targetClip = nullptr;
    Track *targetTrack = nullptr;
    core::types::TimeRange previousRange{};

    for (Track &track : sequence->tracks())
    {
        Clip *clip = track.findClip(data.clipId);

        if (clip != nullptr)
        {
            targetClip = clip;
            targetTrack = &track;
            previousRange = clip->sourceRange();
            break;
        }
    }

    if (targetClip == nullptr || targetTrack == nullptr)
    {
        return core::errors::Result<EditOperation>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Unknown clip",
                                 "no clip with this identity exists in the "
                                 "sequence"));
    }

    const auto modified = targetClip->withSourceRange(data.to);

    if (!modified)
    {
        return core::errors::Result<EditOperation>::failure(
            modified.error().withContext("trimming clip"));
    }

    const auto replaced =
        targetTrack->replaceClip(data.clipId, std::move(modified.value()));

    if (!replaced)
    {
        return core::errors::Result<EditOperation>::failure(
            replaced.error().withContext("trimming clip"));
    }

    EditOperation operation;
    operation.type = EditOpType::TrimClip;
    TrimClipData forward;
    forward.sequenceId = data.sequenceId;
    forward.clipId = data.clipId;
    forward.from = previousRange;
    forward.to = data.to;
    TrimClipData inverse;
    inverse.sequenceId = data.sequenceId;
    inverse.clipId = data.clipId;
    inverse.from = data.to;
    inverse.to = previousRange;
    operation.forward = std::move(forward);
    operation.inverse = std::move(inverse);

    return core::errors::Result<EditOperation>::success(std::move(operation));
}

} // namespace keymist::project::edit
