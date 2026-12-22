#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/Marker.h"
#include "keymist/project/ProjectTypes.h"

#include <optional>
#include <string>
#include <vector>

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
// - Clip markers use sourceRange coordinates. Sequence markers use timeline
//   coordinates; the two coordinate spaces are never mixed.
//
// A clip is exactly one media role: video or audio. The kind must match the
// owning track type. Clips that belong together keep independent ClipIds and
// may share an optional LinkGroupId. A link group is a relationship, not an
// owner, and is validated by the sequence.
//
// The default value is invalid. Use create().
class Clip final
{
public:
    Clip() = default;

    [[nodiscard]] static core::errors::Result<Clip>
    create(core::types::ClipId id, core::types::MediaId mediaId, ClipType type,
           core::types::TimeValue timelineStart,
           core::types::TimeRange sourceRange, std::string name = {},
           std::optional<core::types::LinkGroupId> linkGroup = std::nullopt);

    [[nodiscard]] static core::errors::Result<Clip>
    create(core::types::MediaId mediaId, ClipType type,
           core::types::TimeValue timelineStart,
           core::types::TimeRange sourceRange, std::string name = {},
           std::optional<core::types::LinkGroupId> linkGroup = std::nullopt);

    [[nodiscard]] const core::types::ClipId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const core::types::MediaId &mediaId() const noexcept
    {
        return mediaId_;
    }

    [[nodiscard]] ClipType type() const noexcept
    {
        return type_;
    }

    [[nodiscard]] bool isVideo() const noexcept
    {
        return type_ == ClipType::Video;
    }

    [[nodiscard]] bool isAudio() const noexcept
    {
        return type_ == ClipType::Audio;
    }

    [[nodiscard]] core::types::TimeValue timelineStart() const noexcept
    {
        return timelineStart_;
    }

    // Half-open end on the sequence timeline. Because the project does not
    // support speed changes, duration is sourceRange().duration().
    [[nodiscard]] core::types::TimeValue timelineEnd() const noexcept
    {
        return timelineStart_ + sourceRange_.duration();
    }

    [[nodiscard]] const core::types::TimeRange &sourceRange() const noexcept
    {
        return sourceRange_;
    }

    [[nodiscard]] core::types::TimeValue sourceIn() const noexcept
    {
        return sourceRange_.start();
    }

    [[nodiscard]] core::types::TimeValue sourceOut() const noexcept
    {
        return sourceRange_.end();
    }

    [[nodiscard]] core::types::TimeValue sourceDuration() const noexcept
    {
        return sourceRange_.duration();
    }

    [[nodiscard]] std::optional<core::types::LinkGroupId>
    linkGroup() const noexcept
    {
        return linkGroup_;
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

    [[nodiscard]] const std::vector<Marker> &markers() const noexcept
    {
        return markers_;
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

    [[nodiscard]] core::errors::Result<Clip>
    withLinkGroup(std::optional<core::types::LinkGroupId> linkGroup) const;

    // Adds one clip marker. The marker position must be contained by the clip's
    // current half-open source range. Marker identity must be unique within the
    // clip.
    [[nodiscard]] core::errors::Result<Clip>
    withAddedMarker(Marker marker) const;

    // Removes one clip marker. Returns an error when the identity is unknown.
    [[nodiscard]] core::errors::Result<Clip>
    withRemovedMarker(const core::types::MarkerId &markerId) const;

    [[nodiscard]] Clip withEnabled(bool enabled) const;

    friend bool operator==(const Clip &lhs, const Clip &rhs) = default;

private:
    Clip(core::types::ClipId id, core::types::MediaId mediaId, ClipType type,
         core::types::TimeValue timelineStart,
         core::types::TimeRange sourceRange, std::string name,
         std::optional<core::types::LinkGroupId> linkGroup);

    core::types::ClipId id_{};
    core::types::MediaId mediaId_{};
    ClipType type_ = ClipType::Video;
    core::types::TimeValue timelineStart_{};
    core::types::TimeRange sourceRange_{};
    std::optional<core::types::LinkGroupId> linkGroup_;
    std::string name_;
    bool enabled_ = true;
    std::vector<Marker> markers_;
};

} // namespace keymist::project
