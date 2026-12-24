#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Version.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectValidation.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace keymist::application
{

// Owns the active project document for one application session.
//
// The session is the application layer's explicit owner of mutable project
// state. It keeps the document, its optional file path, the dirty bit, and the
// most recent validation report together so services and future UI adapters do
// not each maintain a competing state copy. The domain model remains owned by
// keymist_project; this class adds application-session concerns only:
//
// - create/open/close/save/save-as lifecycle;
// - unsaved-change protection when a modified project would be replaced or
//   closed;
// - transactional mutation through replaceProject(), which validates a
//   candidate before publishing it and marks the session modified only when
//   the document actually changed;
// - update of ProjectMetadata::modifiedAt before saving, because keymist_project_io
//   deliberately leaves that decision to the caller.
//
// The session does not touch media files, probe media, read JSON, or depend on
// Qt. It is single-owner state: it must be used by one thread at a time. An
// active project is modified when it has unsaved changes; a newly created
// project is modified until it is first saved because it has no file yet.
class ProjectSession final
{
public:
    using Clock = std::function<project::WallClockTime()>;

    explicit ProjectSession(core::types::Version applicationVersion,
                            Clock clock = {});

    ProjectSession(const ProjectSession &) = delete;
    ProjectSession &operator=(const ProjectSession &) = delete;
    ProjectSession(ProjectSession &&) = delete;
    ProjectSession &operator=(ProjectSession &&) = delete;
    ~ProjectSession() = default;

    [[nodiscard]] bool hasProject() const noexcept
    {
        return document_.has_value();
    }

    [[nodiscard]] bool isModified() const noexcept
    {
        return modified_;
    }

    // Returns nullptr when no project is open. The returned document is
    // read-only; all mutation must go through the session or a service.
    [[nodiscard]] const project::ProjectDocument *project() const noexcept
    {
        return document_ ? &*document_ : nullptr;
    }

    [[nodiscard]] const std::optional<std::filesystem::path> &
    filePath() const noexcept
    {
        return filePath_;
    }

    [[nodiscard]] core::types::Version applicationVersion() const noexcept
    {
        return applicationVersion_;
    }

    // Report from the last committed open/mutation/save. Returns nullptr when
    // no project is open. Warnings are retained; errors never reach an active
    // session.
    [[nodiscard]] const project::ValidationReport *
    validationReport() const noexcept
    {
        return validationReport_ ? &*validationReport_ : nullptr;
    }

    // Validates the current document without modifying session state. Returns
    // an empty report when no project is open.
    [[nodiscard]] project::ValidationReport validate() const;

    // Creates an empty project and makes it the active project. The new project
    // has no file path and is marked modified until saved. When a project is
    // already open, it must be unmodified or discardUnsavedChanges must be
    // true; otherwise the call fails with OperationCancelled and leaves the
    // current project untouched.
    [[nodiscard]] core::errors::Result<void>
    createNew(std::string name, bool discardUnsavedChanges = false,
              std::string rootBinName = "Media");

    // Loads and validates a project file into a new active project. The
    // current project is protected exactly like createNew(). A load failure
    // leaves the current project, path, and dirty state untouched.
    [[nodiscard]] core::errors::Result<void>
    open(std::filesystem::path path, bool discardUnsavedChanges = false);

    // Saves to filePath(). Fails with InvalidArgument when the project has
    // never been saved; use saveAs() first. When the session is modified, the
    // document's modifiedAt is advanced to the current clock time before the
    // atomic save. A failure leaves the active document, dirty state, and path
    // unchanged.
    [[nodiscard]] core::errors::Result<void> save();

    // Saves to the supplied path and makes it the project's file path on
    // success. An empty path is rejected with InvalidArgument. A failure leaves
    // the previous file path and dirty state unchanged.
    [[nodiscard]] core::errors::Result<void> saveAs(std::filesystem::path path);

    // Closes the active project. A modified project is protected unless
    // discardUnsavedChanges is true. Closing when no project is open succeeds.
    [[nodiscard]] core::errors::Result<void>
    close(bool discardUnsavedChanges = false);

    // Solves transactional cross-service coordination: services mutate a copy
    // of the current document, then publish it here. The candidate must have
    // the active project identity and pass full project validation; errors
    // leave the session unchanged. A successful changed candidate marks the
    // session modified. Metadata modifiedAt is not advanced here; saving owns
    // that decision.
    [[nodiscard]] core::errors::Result<void>
    replaceProject(project::ProjectDocument candidate);

    // Current wall-clock time from the injected clock, or system_clock::now()
    // when no clock was supplied.
    [[nodiscard]] project::WallClockTime currentTime() const;

private:
    [[nodiscard]] core::errors::Result<void>
    ensureCanReplace(bool discardUnsavedChanges) const;
    [[nodiscard]] core::errors::Result<void>
    saveTo(const std::filesystem::path &path);

    core::types::Version applicationVersion_;
    Clock clock_;
    std::optional<project::ProjectDocument> document_;
    std::optional<std::filesystem::path> filePath_;
    std::optional<project::ValidationReport> validationReport_;
    bool modified_ = false;
};

} // namespace keymist::application
