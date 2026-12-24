#include "keymist/application/TimelineService.h"

#include "ApplicationError.h"
#include "keymist/application/ProjectSession.h"

#include <utility>

namespace keymist::application
{

namespace
{

core::errors::Error noActiveProjectError(std::string context)
{
    return detail::applicationError(
               core::errors::ErrorCode::ResourceUnavailable,
               "No active project",
               "a project must be open before timeline sequences can be "
               "edited")
        .withContext(std::move(context));
}

} // namespace

TimelineService::TimelineService(ProjectSession &session) noexcept
    : session_(session)
{
}

core::errors::Result<core::types::SequenceId>
TimelineService::addSequence(const AddSequenceRequest &request)
{
    const project::ProjectDocument *project = session_.project();

    if (project == nullptr)
    {
        return core::errors::Result<core::types::SequenceId>::failure(
            noActiveProjectError("adding timeline sequence"));
    }

    project::ProjectDocument candidate = *project;
    const auto added =
        request.config.has_value()
            ? candidate.addSequence(request.name, *request.config)
            : candidate.addSequence(request.name);

    if (!added)
    {
        return core::errors::Result<core::types::SequenceId>::failure(
            added.error().withContext("adding timeline sequence"));
    }

    const core::types::SequenceId sequenceId = added.value();
    const auto committed = session_.replaceProject(std::move(candidate));

    if (!committed)
    {
        return core::errors::Result<core::types::SequenceId>::failure(
            committed.error().withContext("adding timeline sequence"));
    }

    return core::errors::Result<core::types::SequenceId>::success(
        sequenceId);
}

core::errors::Result<void>
TimelineService::removeSequence(const core::types::SequenceId &sequenceId)
{
    const project::ProjectDocument *project = session_.project();

    if (project == nullptr)
    {
        return core::errors::Result<void>::failure(
            noActiveProjectError("removing timeline sequence"));
    }

    project::ProjectDocument candidate = *project;
    const auto removed = candidate.removeSequence(sequenceId);

    if (!removed)
    {
        return core::errors::Result<void>::failure(
            removed.error().withContext("removing timeline sequence"));
    }

    const auto committed = session_.replaceProject(std::move(candidate));

    if (!committed)
    {
        return core::errors::Result<void>::failure(
            committed.error().withContext("removing timeline sequence"));
    }

    return core::errors::Result<void>::success();
}

} // namespace keymist::application
