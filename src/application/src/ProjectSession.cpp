#include "keymist/application/ProjectSession.h"

#include "ApplicationError.h"

#include "keymist/project_io/ProjectFile.h"

#include <chrono>
#include <utility>

namespace keymist::application
{

namespace
{

core::errors::Error unsavedChangesError()
{
    return detail::applicationError(
               core::errors::ErrorCode::OperationCancelled,
               "Project has unsaved changes",
               "save the active project or explicitly discard unsaved "
               "changes before replacing, opening, creating, or closing it")
        .withContext("protecting unsaved project changes");
}

} // namespace

ProjectSession::ProjectSession(core::types::Version applicationVersion,
                               Clock clock)
    : applicationVersion_(applicationVersion), clock_(std::move(clock))
{
}

project::WallClockTime ProjectSession::currentTime() const
{
    if (clock_)
    {
        return clock_();
    }

    return std::chrono::system_clock::now();
}

project::ValidationReport ProjectSession::validate() const
{
    if (!document_)
    {
        return {};
    }

    return project::validateProject(*document_);
}

core::errors::Result<void>
ProjectSession::ensureCanReplace(bool discardUnsavedChanges) const
{
    if (document_.has_value() && modified_ && !discardUnsavedChanges)
    {
        return core::errors::Result<void>::failure(unsavedChangesError());
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void> ProjectSession::createNew(
    std::string name, bool discardUnsavedChanges, std::string rootBinName)
{
    const auto allowed = ensureCanReplace(discardUnsavedChanges);

    if (!allowed)
    {
        return allowed;
    }

    auto created = project::ProjectDocument::createEmpty(
        std::move(name), currentTime(), applicationVersion_,
        std::move(rootBinName));

    if (!created)
    {
        return core::errors::Result<void>::failure(
            created.error().withContext("creating new project"));
    }

    project::ProjectDocument candidate = std::move(created).value();
    const auto report = project::validateProject(candidate);

    if (report.hasErrors())
    {
        return core::errors::Result<void>::failure(
            detail::validationError(report, "New project failed validation")
                .withContext("creating new project"));
    }

    document_ = std::move(candidate);
    filePath_.reset();
    validationReport_ = report;
    modified_ = true;
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
ProjectSession::open(std::filesystem::path path, bool discardUnsavedChanges)
{
    const auto allowed = ensureCanReplace(discardUnsavedChanges);

    if (!allowed)
    {
        return allowed;
    }

    if (path.empty())
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid project file path", "the project path is empty")
                .withContext("opening project"));
    }

    auto loaded = project_io::loadProject(path);

    if (!loaded)
    {
        return core::errors::Result<void>::failure(
            loaded.error().withContext("opening project"));
    }

    project_io::ProjectLoadResult payload = std::move(loaded).value();

    document_ = std::move(payload.document);
    filePath_ = std::move(path);
    validationReport_ = std::move(payload.validation);
    modified_ = false;
    return core::errors::Result<void>::success();
}

core::errors::Result<void> ProjectSession::save()
{
    if (!document_)
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::ResourceUnavailable,
                "No active project", "there is no open project to save")
                .withContext("saving project"));
    }

    if (!filePath_)
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Project has no file path",
                "saveAs() is required before save() can write the project")
                .withContext("saving project"));
    }

    return saveTo(*filePath_);
}

core::errors::Result<void> ProjectSession::saveAs(std::filesystem::path path)
{
    if (!document_)
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::ResourceUnavailable,
                "No active project", "there is no open project to save")
                .withContext("saving project"));
    }

    if (path.empty())
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid project file path", "the project path is empty")
                .withContext("saving project"));
    }

    return saveTo(path);
}

core::errors::Result<void>
ProjectSession::saveTo(const std::filesystem::path &path)
{
    project::ProjectDocument candidate = *document_;

    if (modified_)
    {
        const auto metadata =
            candidate.metadata().withModifiedAt(currentTime());

        if (!metadata)
        {
            return core::errors::Result<void>::failure(
                metadata.error().withContext(
                    "updating project metadata before saving"));
        }

        const auto applied = candidate.setMetadata(metadata.value());

        if (!applied)
        {
            return core::errors::Result<void>::failure(
                applied.error().withContext(
                    "updating project metadata before saving"));
        }
    }

    const auto report = project::validateProject(candidate);

    if (report.hasErrors())
    {
        return core::errors::Result<void>::failure(
            detail::validationError(report, "Cannot save an invalid project")
                .withContext("saving project"));
    }

    const auto saved = project_io::saveProject(candidate, path);

    if (!saved)
    {
        return core::errors::Result<void>::failure(
            saved.error().withContext("saving project"));
    }

    document_ = std::move(candidate);
    filePath_ = path;
    validationReport_ = report;
    modified_ = false;
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
ProjectSession::close(bool discardUnsavedChanges)
{
    if (!document_)
    {
        return core::errors::Result<void>::success();
    }

    const auto allowed = ensureCanReplace(discardUnsavedChanges);

    if (!allowed)
    {
        return allowed;
    }

    document_.reset();
    filePath_.reset();
    validationReport_.reset();
    modified_ = false;
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
ProjectSession::replaceProject(project::ProjectDocument candidate)
{
    if (!document_)
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::ResourceUnavailable,
                "No active project",
                "cannot replace a project document when no project is open")
                .withContext("replacing project document"));
    }

    if (candidate.id() != document_->id())
    {
        return core::errors::Result<void>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Cannot replace project with a different project identity",
                "project identity is stable for the lifetime of a session")
                .withContext("replacing project document"));
    }

    const auto report = project::validateProject(candidate);

    if (report.hasErrors())
    {
        return core::errors::Result<void>::failure(
            detail::validationError(report,
                                    "Cannot apply an invalid project state")
                .withContext("replacing project document"));
    }

    const bool changed = !(candidate == *document_);
    document_ = std::move(candidate);
    validationReport_ = report;

    if (changed)
    {
        modified_ = true;
    }

    return core::errors::Result<void>::success();
}

} // namespace keymist::application
