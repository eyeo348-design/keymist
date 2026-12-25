#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/video/SequenceConfig.h"
#include "keymist/project/Marker.h"
#include "keymist/project/ProjectTypes.h"
#include "keymist/project/Track.h"

#include <optional>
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
// Duration is derived, not stored twice:
// - contentEnd() is the latest clip end across all tracks.
// - explicitEnd() is an optional user-defined sequence end.
// - duration() is explicitEnd() when set, otherwise contentEnd().
// The playback range is [0, duration()). Content after an explicit end is kept
// and reported by validation; it is never silently deleted or rewritten.
//
// Sequence markers use timeline coordinates. Clip markers use source-local
// coordinates and are owned by their clip.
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

    [[nodiscard]] std::vector<Track> &tracks() noexcept
    {
        return tracks_;
    }

    [[nodiscard]] const std::vector<Marker> &markers() const noexcept
    {
        return markers_;
    }

    [[nodiscard]] std::optional<core::types::TimeValue>
    explicitEnd() const noexcept
    {
        return explicitEnd_;
    }

    // Latest clip end across all tracks, regardless of track or clip enabled
    // state. Disabled content still occupies timeline space. Never stored.
    [[nodiscard]] core::types::TimeValue contentEnd() const noexcept;

    // Effective sequence duration from the timeline origin. This is
    // explicitEnd() when set, otherwise contentEnd(). The playback range is
    // [0, duration()).
    [[nodiscard]] core::types::TimeValue duration() const noexcept;

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<void> rename(std::string name);

    // Replaces the sequence format. Existing clips keep their stored times; the
    // model does not rescale or reinterpret them.
    [[nodiscard]] core::errors::Result<void>
    setConfig(core::video::SequenceConfig config);

    // Sets or clears the optional user-defined end. A value, when present, must
    // not be negative. Content beyond the end is preserved.
    [[nodiscard]] core::errors::Result<void>
    setExplicitEnd(std::optional<core::types::TimeValue> end);

    [[nodiscard]] core::errors::Result<void> addMarker(Marker marker);

    [[nodiscard]] core::errors::Result<void>
    removeMarker(const core::types::MarkerId &markerId);

    [[nodiscard]] const Marker *findMarker(const core::types::MarkerId &
                                               markerId) const noexcept;

    [[nodiscard]] Marker *findMarker(const core::types::MarkerId &markerId)
        noexcept;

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
    std::optional<core::types::TimeValue> explicitEnd_;
    std::vector<Track> tracks_;
    std::vector<Marker> markers_;
};

} // namespace keymist::project
