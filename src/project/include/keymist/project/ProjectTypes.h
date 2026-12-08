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
