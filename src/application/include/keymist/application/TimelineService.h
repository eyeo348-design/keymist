#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/video/SequenceConfig.h"

#include <optional>
#include <string>

namespace keymist::application
{

class ProjectSession;

// Request to add a sequence to the active project. When config is absent the
// project's default sequence configuration is used.
struct AddSequenceRequest
{
    std::string name;
    std::optional<core::video::SequenceConfig> config;
};

// Coordinates the sequence-level timeline workflows that exist in the project
// domain today: adding and removing a Sequence. It owns no sequence, track, or
// clip values. It copies the active project, calls the ProjectDocument operation,
// and publishes the result through ProjectSession::replaceProject() so the
// project validates before the session becomes modified.
//
// Editing operations such as trim, split, move, ripple, link/unlink, and undo
// are not implemented in the domain yet and deliberately have no placeholder
// methods here.
class TimelineService final
{
public:
    explicit TimelineService(ProjectSession &session) noexcept;

    TimelineService(const TimelineService &) = delete;
    TimelineService &operator=(const TimelineService &) = delete;
    TimelineService(TimelineService &&) = delete;
    TimelineService &operator=(TimelineService &&) = delete;
    ~TimelineService() = default;

    // Fails with ResourceUnavailable when no project is open. Domain validation
    // or configuration errors leave the project and dirty state unchanged.
    [[nodiscard]] core::errors::Result<core::types::SequenceId>
    addSequence(const AddSequenceRequest &request);

    // Removes an empty sequence. Removing a sequence that still contains
    // markers or clips fails and leaves the project unchanged.
    [[nodiscard]] core::errors::Result<void>
    removeSequence(const core::types::SequenceId &sequenceId);

private:
    ProjectSession &session_;
};

} // namespace keymist::application
