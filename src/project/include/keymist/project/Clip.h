#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/ProjectTypes.h"

#include <string>

namespace keymist::project
{

// A non-destructive reference to source media placed on a track.
//
// Time model:
// - timelineStart is the clip start on the sequence timeline, in the project's
//   240 kHz editing-time ticks.
// - sourceRange is a half-open [start, end) range of source-local editing-time
//   offsets. It is not an absolute media timestamp. The media layer remains
//   responsible for mapping those offsets to actual file timestamps, so a source
//   is never assumed to begin at zero.
// - A clip's timeline duration is exactly sourceRange.duration(). Speed changes
//   are not implemented, so duration is not scaled.
//
// The default value is invalid. Use create().
class Clip final
{
public:
    Clip() = default;

    [[nodiscard]] static core::errors::Result<Clip>
    create(core::types::ClipId id, core::types::MediaId mediaId,
           core::types::TimeValue timelineStart, core::types::TimeRange sourceRange,
           std::string name = {});

    [[nodiscard]] static core::errors::Result<Clip>
    create(core::types::MediaId mediaId, core::types::TimeValue timelineStart,
           core::types::TimeRange sourceRange, std::string name = {});

    [[nodiscard]] const core::types::ClipId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const core::types::MediaId &mediaId() const noexcept
    {
        return mediaId_;
    }

    [[nodiscard]] core::types::TimeValue timelineStart() const noexcept
    {
        return timelineStart_;
    }

    [[nodiscard]] const core::types::TimeRange &sourceRange() const noexcept
    {
        return sourceRange_;
    }

    // Empty means "use the referenced media asset's display name".
    [[nodiscard]] const std::string &name() const noexcept
    {
        return name_;
    }

    [[nodiscard]] bool isEnabled() const noexcept
    {
        return enabled_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] bool usesMedia(core::types::MediaId mediaId) const noexcept
    {
        return mediaId_ == mediaId;
    }

    [[nodiscard]] core::errors::Result<Clip>
    withName(std::string name) const;

    [[nodiscard]] core::errors::Result<Clip>
    withTimelineStart(core::types::TimeValue timelineStart) const;

    [[nodiscard]] core::errors::Result<Clip>
    withSourceRange(core::types::TimeRange sourceRange) const;

    [[nodiscard]] Clip withEnabled(bool enabled) const;

    friend bool operator==(const Clip &lhs, const Clip &rhs) = default;

private:
    Clip(core::types::ClipId id, core::types::MediaId mediaId,
         core::types::TimeValue timelineStart, core::types::TimeRange sourceRange,
         std::string name);

    core::types::ClipId id_{};
    core::types::MediaId mediaId_{};
    core::types::TimeValue timelineStart_{};
    core::types::TimeRange sourceRange_{};
    std::string name_;
    bool enabled_ = true;
};

} // namespace keymist::project
