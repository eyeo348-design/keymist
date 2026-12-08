#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Version.h"

#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>

namespace keymist::project
{

// Wall-clock time is used for project metadata only. It is deliberately
// different from keymist::core::types::TimeValue, which is editing time, and
// from media timestamps, which belong to source media. Project metadata
// timestamps are never used as object identities.
using WallClockTime = std::chrono::system_clock::time_point;

// Maximum display-name length in UTF-8 bytes for project-owned objects.
inline constexpr std::size_t kMaxObjectNameLength = 200;

// The current on-disk project format version. Serialization is not implemented
// yet; the value lets a future loader recognize an older or newer document.
inline constexpr core::types::Version kProjectFormatVersion{1, 0, 0};

// The broad category of an imported media asset. Image covers still images;
// Other is a deliberate non-empty fallback for a supported media kind that the
// model does not need to distinguish yet.
enum class MediaType : int
{
    Video = 0,
    Audio = 1,
    Image = 2,
    Other = 3,
};

constexpr bool isKnownMediaType(MediaType type) noexcept
{
    switch (type)
    {
    case MediaType::Video:
    case MediaType::Audio:
    case MediaType::Image:
    case MediaType::Other:
        return true;
    }

    return false;
}

constexpr std::string_view toString(MediaType type) noexcept
{
    switch (type)
    {
    case MediaType::Video:
        return "Video";
    case MediaType::Audio:
        return "Audio";
    case MediaType::Image:
        return "Image";
    case MediaType::Other:
        return "Other";
    }

    return "UnknownMediaType";
}

// Whether the referenced media file is expected to be usable. Availability is
// explicit metadata, not a filesystem check. Missing media does not remove the
// asset or invalidate the project.
enum class MediaAvailability : int
{
    Unknown = 0,
    Available = 1,
    Missing = 2,
};

constexpr bool isKnownMediaAvailability(MediaAvailability availability) noexcept
{
    switch (availability)
    {
    case MediaAvailability::Unknown:
    case MediaAvailability::Available:
    case MediaAvailability::Missing:
        return true;
    }

    return false;
}

constexpr std::string_view toString(MediaAvailability availability) noexcept
{
    switch (availability)
    {
    case MediaAvailability::Unknown:
        return "Unknown";
    case MediaAvailability::Available:
        return "Available";
    case MediaAvailability::Missing:
        return "Missing";
    }

    return "UnknownMediaAvailability";
}

// The two track categories supported by Keymist 0.1.
enum class TrackType : int
{
    Video = 0,
    Audio = 1,
};

constexpr bool isKnownTrackType(TrackType type) noexcept
{
    switch (type)
    {
    case TrackType::Video:
    case TrackType::Audio:
        return true;
    }

    return false;
}

constexpr std::string_view toString(TrackType type) noexcept
{
    switch (type)
    {
    case TrackType::Video:
        return "Video";
    case TrackType::Audio:
        return "Audio";
    }

    return "UnknownTrackType";
}

// True when a project, sequence, track, bin, media asset, or clip display name
// is acceptable. Names are labels, not identities, and duplicate names are
// allowed. The rule is intentionally simple: non-empty, at most
// kMaxObjectNameLength UTF-8 bytes, no control characters, and no leading or
// trailing space.
[[nodiscard]] bool isValidObjectName(std::string_view name) noexcept;

// Returns a descriptive error when isValidObjectName() is false. The objectKind
// string names the kind of value, for example "sequence" or "media asset".
[[nodiscard]] core::errors::Result<void>
validateObjectName(std::string_view name, std::string_view objectKind);

} // namespace keymist::project
