#pragma once

#include "keymist/application/MediaImportService.h"
#include "keymist/application/ProjectSession.h"
#include "keymist/application/TimelineService.h"

#include "keymist/core/types/Version.h"
#include "keymist/media/probe/ProbeBackend.h"
#include "keymist/media/probe/ProbeService.h"

#include <memory>
#include <utility>

namespace keymist::application
{

// Owns the application-level services and their shared dependencies in one
// explicit composition object. The declaration order is the construction order:
//
//   ProjectSession -> ProbeService -> MediaImportService -> TimelineService
//
// Destruction runs in reverse, so the probe service stops and joins its workers
// after every service that borrows it has been destroyed, and the session
// outlives every service that borrows it. Nothing here is global or lazily
// resolved; the composition root creates one instance and passes individual
// service references to consumers.
class ApplicationServices final
{
public:
    struct Dependencies
    {
        core::types::Version applicationVersion;
        ProjectSession::Clock clock;
        std::unique_ptr<media::probe::ProbeBackend> probeBackend;
        media::probe::ProbeService::Config probeConfig;
    };

    explicit ApplicationServices(Dependencies dependencies);

    ApplicationServices(const ApplicationServices &) = delete;
    ApplicationServices &operator=(const ApplicationServices &) = delete;
    ApplicationServices(ApplicationServices &&) = delete;
    ApplicationServices &operator=(ApplicationServices &&) = delete;
    ~ApplicationServices() = default;

    [[nodiscard]] ProjectSession &projectSession() noexcept
    {
        return projectSession_;
    }

    [[nodiscard]] const ProjectSession &projectSession() const noexcept
    {
        return projectSession_;
    }

    [[nodiscard]] media::probe::ProbeService &probeService() noexcept
    {
        return probeService_;
    }

    [[nodiscard]] MediaImportService &mediaImport() noexcept
    {
        return mediaImport_;
    }

    [[nodiscard]] const MediaImportService &mediaImport() const noexcept
    {
        return mediaImport_;
    }

    [[nodiscard]] TimelineService &timeline() noexcept
    {
        return timeline_;
    }

    [[nodiscard]] const TimelineService &timeline() const noexcept
    {
        return timeline_;
    }

private:
    ProjectSession projectSession_;
    media::probe::ProbeService probeService_;
    MediaImportService mediaImport_;
    TimelineService timeline_;
};

} // namespace keymist::application
