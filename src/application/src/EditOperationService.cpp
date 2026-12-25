#include "keymist/application/EditOperationService.h"

#include "ApplicationError.h"
#include "keymist/application/ProjectSession.h"

#include <type_traits>
#include <utility>
#include <variant>

namespace keymist::application
{

namespace
{

core::errors::Error noActiveProjectError(std::string context)
{
    return detail::applicationError(
               core::errors::ErrorCode::ResourceUnavailable,
               "No active project",
               "a project must be open before timeline edits can be applied")
        .withContext(std::move(context));
}

} // namespace

EditOperations::EditOperations(ProjectSession &session) noexcept
    : session_(session)
{
}

core::errors::Result<project::ProjectDocument>
EditOperations::candidateDocument() const
{
    const project::ProjectDocument *project = session_.project();

    if (project == nullptr)
    {
        return core::errors::Result<project::ProjectDocument>::failure(
            noActiveProjectError("editing timeline"));
    }

    return core::errors::Result<project::ProjectDocument>::success(*project);
}

core::errors::Result<void>
EditOperations::publish(project::ProjectDocument candidate) const
{
    const auto committed = session_.replaceProject(std::move(candidate));

    if (!committed)
    {
        return core::errors::Result<void>::failure(
            committed.error().withContext("publishing timeline edit"));
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<project::edit::EditOperation>
EditOperations::addClip(core::types::SequenceId sequenceId,
                        core::types::TrackId trackId,
                        core::types::MediaId mediaId,
                        project::ClipType clipType,
                        core::types::TimeValue timelineStart,
                        core::types::TimeRange sourceRange,
                        std::string name,
                        std::optional<core::types::LinkGroupId> linkGroup)
{
    auto candidate = candidateDocument();
    if (!candidate)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            candidate.error());
    }

    project::edit::AddClipData data;
    data.sequenceId = sequenceId;
    data.trackId = trackId;
    data.mediaId = mediaId;
    data.clipType = clipType;
    data.timelineStart = timelineStart;
    data.sourceRange = sourceRange;
    data.name = std::move(name);
    data.linkGroup = std::move(linkGroup);

    const auto operation =
        project::edit::addClip(candidate.value(), data);

    if (!operation)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            operation.error());
    }

    const auto committed = publish(std::move(candidate.value()));

    if (!committed)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            committed.error());
    }

    return core::errors::Result<project::edit::EditOperation>::success(
        std::move(operation.value()));
}

core::errors::Result<project::edit::EditOperation>
EditOperations::removeClip(core::types::SequenceId sequenceId,
                           core::types::ClipId clipId)
{
    // The clip must be located before removal so its complete state can be
    // captured for the inverse (re-add) operation.
    const project::ProjectDocument *project = session_.project();

    if (project == nullptr)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            noActiveProjectError("removing clip"));
    }

    project::edit::RemoveClipData data{};
    data.sequenceId = sequenceId;
    data.clipId = clipId;

    bool found = false;

    for (const project::Sequence &sequence : project->sequences())
    {
        if (sequence.id() != sequenceId)
        {
            continue;
        }

        for (const project::Track &track : sequence.tracks())
        {
            const project::Clip *clip = track.findClip(clipId);

            if (clip == nullptr)
            {
                continue;
            }

            data.trackId = track.id();
            data.mediaId = clip->mediaId();
            data.clipType = clip->type();
            data.timelineStart = clip->timelineStart();
            data.sourceRange = clip->sourceRange();
            data.name = clip->name();
            data.linkGroup = clip->linkGroup();
            data.markers = clip->markers();
            found = true;
            break;
        }

        if (found)
        {
            break;
        }
    }

    if (!found)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument, "Unknown clip",
                "no clip with this identity exists in the sequence"));
    }

    auto candidate = candidateDocument();
    if (!candidate)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            candidate.error());
    }

    const auto operation = project::edit::removeClip(candidate.value(), data);

    if (!operation)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            operation.error());
    }

    const auto committed = publish(std::move(candidate.value()));

    if (!committed)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            committed.error());
    }

    return core::errors::Result<project::edit::EditOperation>::success(
        std::move(operation.value()));
}

core::errors::Result<project::edit::EditOperation>
EditOperations::moveClip(core::types::SequenceId sequenceId,
                         core::types::ClipId clipId,
                         core::types::TimeValue newTimelineStart)
{
    project::edit::MoveClipData data;
    data.sequenceId = sequenceId;
    data.clipId = clipId;
    data.to = newTimelineStart;

    auto candidate = candidateDocument();
    if (!candidate)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            candidate.error());
    }

    const auto operation = project::edit::moveClip(candidate.value(), data);

    if (!operation)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            operation.error());
    }

    const auto committed = publish(std::move(candidate.value()));

    if (!committed)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            committed.error());
    }

    return core::errors::Result<project::edit::EditOperation>::success(
        std::move(operation.value()));
}

core::errors::Result<project::edit::EditOperation>
EditOperations::trimClip(core::types::SequenceId sequenceId,
                         core::types::ClipId clipId,
                         core::types::TimeRange newSourceRange)
{
    project::edit::TrimClipData data;
    data.sequenceId = sequenceId;
    data.clipId = clipId;
    data.to = newSourceRange;

    auto candidate = candidateDocument();
    if (!candidate)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            candidate.error());
    }

    const auto operation = project::edit::trimClip(candidate.value(), data);

    if (!operation)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            operation.error());
    }

    const auto committed = publish(std::move(candidate.value()));

    if (!committed)
    {
        return core::errors::Result<project::edit::EditOperation>::failure(
            committed.error());
    }

    return core::errors::Result<project::edit::EditOperation>::success(
        std::move(operation.value()));
}

core::errors::Result<void>
EditOperations::applyData(const EditData &data) const
{
    auto candidate = candidateDocument();
    if (!candidate)
    {
        return core::errors::Result<void>::failure(candidate.error());
    }

    const auto applied = std::visit(
        [&candidate](const auto &operationData)
            -> core::errors::Result<project::edit::EditOperation>
        {
            using T = std::decay_t<decltype(operationData)>;

            if constexpr (std::is_same_v<T, project::edit::AddClipData>)
            {
                return project::edit::addClip(candidate.value(), operationData);
            }
            else if constexpr (std::is_same_v<T,
                                              project::edit::RemoveClipData>)
            {
                return project::edit::removeClip(candidate.value(),
                                                 operationData);
            }
            else if constexpr (std::is_same_v<T, project::edit::MoveClipData>)
            {
                return project::edit::moveClip(candidate.value(),
                                               operationData);
            }
            else
            {
                return project::edit::trimClip(candidate.value(),
                                               operationData);
            }
        },
        data);

    if (!applied)
    {
        return core::errors::Result<void>::failure(applied.error());
    }

    return publish(std::move(candidate.value()));
}

core::errors::Result<void>
EditOperations::applyForward(const project::edit::EditOperation &operation)
{
    return applyData(operation.forward);
}

core::errors::Result<void>
EditOperations::applyInverse(const project::edit::EditOperation &operation)
{
    return applyData(operation.inverse);
}

} // namespace keymist::application
