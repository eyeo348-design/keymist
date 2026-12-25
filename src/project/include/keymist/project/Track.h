#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/Clip.h"
#include "keymist/project/ProjectTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace keymist::project
{

// A video or audio track owned by one sequence.
//
// order is an explicit non-negative ordering value within the track's type. It
// is not derived from vector position, so reordering does not change identity.
// Two video tracks and two audio tracks may share the same order because video
// and audio are separate stacks.
//
// The default value is invalid. Use create().
class Track final
{
public:
    Track() = default;

    [[nodiscard]] static core::errors::Result<Track>
    create(core::types::TrackId id, std::string name, TrackType type,
           std::uint32_t order);

    [[nodiscard]] static core::errors::Result<Track>
    create(std::string name, TrackType type, std::uint32_t order);

    [[nodiscard]] const core::types::TrackId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const std::string &name() const noexcept
    {
        return name_;
    }

    [[nodiscard]] TrackType type() const noexcept
    {
        return type_;
    }

    [[nodiscard]] std::uint32_t order() const noexcept
    {
        return order_;
    }

    [[nodiscard]] bool isEnabled() const noexcept
    {
        return enabled_;
    }

    [[nodiscard]] bool isLocked() const noexcept
    {
        return locked_;
    }

    [[nodiscard]] bool isMuted() const noexcept
    {
        return muted_;
    }

    [[nodiscard]] bool isVideo() const noexcept
    {
        return type_ == TrackType::Video;
    }

    [[nodiscard]] bool isAudio() const noexcept
    {
        return type_ == TrackType::Audio;
    }

    [[nodiscard]] const std::vector<Clip> &clips() const noexcept
    {
        return clips_;
    }

    // Half-open end of the last clip on this track. Disabled clips still occupy
    // timeline space. Returns zero for an empty track.
    [[nodiscard]] core::types::TimeValue contentEnd() const noexcept;

    // Implicit gaps between clips in this track, sorted by time. Gaps are not
    // stored objects: they are intervals inside [0, contentEnd()) that no clip
    // covers. Overlapping clips are treated as a union, so an overlap never
    // produces a gap. A disabled clip still occupies its range.
    [[nodiscard]] std::vector<core::types::TimeRange> gaps() const;

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<void> rename(std::string name);

    void setEnabled(bool enabled) noexcept
    {
        enabled_ = enabled;
    }

    void setLocked(bool locked) noexcept
    {
        locked_ = locked;
    }

    // Muting is meaningful only for audio tracks. Video tracks reject it.
    [[nodiscard]] core::errors::Result<void> setMuted(bool muted);

    [[nodiscard]] core::errors::Result<void> addClip(Clip clip);

    // Replaces an existing clip in place, preserving its vector position. The
    // replacement must be valid and type-compatible with this track. Used by
    // edit operations (move, trim) that change a clip's time values without
    // changing its identity or position in the track's clip order.
    [[nodiscard]] core::errors::Result<void>
    replaceClip(const core::types::ClipId &clipId, Clip replacement);

    [[nodiscard]] core::errors::Result<void>
    removeClip(const core::types::ClipId &clipId);

    [[nodiscard]] const Clip *findClip(const core::types::ClipId &clipId) const
        noexcept;

    [[nodiscard]] Clip *findClip(const core::types::ClipId &clipId) noexcept;

    friend bool operator==(const Track &lhs, const Track &rhs) = default;

private:
    Track(core::types::TrackId id, std::string name, TrackType type,
          std::uint32_t order);

    core::types::TrackId id_{};
    std::string name_;
    TrackType type_ = TrackType::Video;
    std::uint32_t order_ = 0;
    bool enabled_ = true;
    bool locked_ = false;
    bool muted_ = false;
    std::vector<Clip> clips_;
};

} // namespace keymist::project
