#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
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
