#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/video/SequenceConfig.h"
#include "keymist/project/ProjectTypes.h"
#include "keymist/project/Track.h"

#include <string>
#include <vector>

namespace keymist::project
{

// One editable timeline owned by the project. A project can contain several
// sequences, and each sequence keeps its own configuration and stable identity.
//
// Tracks are owned by the sequence. Track ordering is explicit through
// Track::order(), never implied by vector position. Changing the sequence
// configuration does not reinterpret existing clip positions; any future
// migration policy is a separate concern.
//
// The default value is invalid. Use create().
class Sequence final
{
public:
    Sequence() = default;

    [[nodiscard]] static core::errors::Result<Sequence>
    create(core::types::SequenceId id, std::string name,
           core::video::SequenceConfig config);

    [[nodiscard]] static core::errors::Result<Sequence>
    create(std::string name, core::video::SequenceConfig config);

    [[nodiscard]] const core::types::SequenceId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const std::string &name() const noexcept
    {
        return name_;
    }

    [[nodiscard]] const core::video::SequenceConfig &config() const noexcept
    {
        return config_;
    }

    [[nodiscard]] const std::vector<Track> &tracks() const noexcept
    {
        return tracks_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<void> rename(std::string name);

    // Replaces the sequence format. Existing clips keep their stored times; the
    // model does not rescale or reinterpret them.
    [[nodiscard]] core::errors::Result<void>
    setConfig(core::video::SequenceConfig config);

    [[nodiscard]] core::errors::Result<void> addTrack(Track track);

    // Rejects removal while the track still contains clips, so clips are never
    // silently discarded.
    [[nodiscard]] core::errors::Result<void>
    removeTrack(const core::types::TrackId &trackId);

    [[nodiscard]] const Track *findTrack(const core::types::TrackId &trackId) const
        noexcept;

    [[nodiscard]] Track *findTrack(const core::types::TrackId &trackId) noexcept;

    friend bool operator==(const Sequence &lhs, const Sequence &rhs) = default;

private:
    Sequence(core::types::SequenceId id, std::string name,
             core::video::SequenceConfig config);

    core::types::SequenceId id_{};
    std::string name_;
    core::video::SequenceConfig config_{};
    std::vector<Track> tracks_;
};

} // namespace keymist::project
