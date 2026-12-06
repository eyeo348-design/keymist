#pragma once

#include "keymist/core/time/FrameRate.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/core/video/VideoResolution.h"

#include <span>
#include <string>
#include <string_view>

namespace keymist::core::video
{

// Categories used to group built-in frame-rate presets. A rate may belong to
// more than one category; 25 fps, for example, is used in cinema and in
// standard video.
enum class FrameRateCategory : unsigned int
{
    Cinema = 1U << 0U,
    StandardVideo = 1U << 1U,
    HighFrameRate = 1U << 2U,
};

constexpr FrameRateCategory operator|(FrameRateCategory lhs,
                                      FrameRateCategory rhs) noexcept
{
    return static_cast<FrameRateCategory>(static_cast<unsigned int>(lhs) |
                                          static_cast<unsigned int>(rhs));
}

constexpr FrameRateCategory operator&(FrameRateCategory lhs,
                                      FrameRateCategory rhs) noexcept
{
    return static_cast<FrameRateCategory>(static_cast<unsigned int>(lhs) &
                                          static_cast<unsigned int>(rhs));
}

constexpr bool hasCategory(FrameRateCategory set,
                           FrameRateCategory value) noexcept
{
    return (set & value) == value;
}

// A built-in frame-rate preset. The id is a stable internal key; displayName is
// a presentation label that may be localized later. Neither replaces the exact
// rational rate.
struct FrameRatePreset
{
    std::string_view id;
    std::string_view displayName;
    time::FrameRate rate;
    FrameRateCategory categories = FrameRateCategory::StandardVideo;
};

enum class ResolutionOrientation : int
{
    Landscape = 0,
    Portrait = 1,
    Square = 2,
};

constexpr std::string_view toString(ResolutionOrientation orientation) noexcept
{
    switch (orientation)
    {
    case ResolutionOrientation::Landscape:
        return "Landscape";
    case ResolutionOrientation::Portrait:
        return "Portrait";
    case ResolutionOrientation::Square:
        return "Square";
    }

    return "UnknownResolutionOrientation";
}

// A built-in resolution preset. The id is stable and independent of the
// display label.
struct ResolutionPreset
{
    std::string_view id;
    std::string_view displayName;
    VideoResolution resolution;
    ResolutionOrientation orientation = ResolutionOrientation::Landscape;
};

// The intended use of a built-in video profile. This is descriptive metadata,
// not a capability claim.
enum class ProfileUsage : int
{
    General = 0,
    Cinema = 1,
    Broadcast = 2,
    Uhd = 3,
    Vertical = 4,
    Square = 5,
};

constexpr std::string_view toString(ProfileUsage usage) noexcept
{
    switch (usage)
    {
    case ProfileUsage::General:
        return "General";
    case ProfileUsage::Cinema:
        return "Cinema";
    case ProfileUsage::Broadcast:
        return "Broadcast";
    case ProfileUsage::Uhd:
        return "Uhd";
    case ProfileUsage::Vertical:
        return "Vertical";
    case ProfileUsage::Square:
        return "Square";
    }

    return "UnknownProfileUsage";
}

// A lightweight, validated video profile. It groups a VideoFormat with a stable
// id, a display label, and intended usage. It does not imply that the current
// pipeline can process the profile; use VideoCapabilities for that.
struct VideoProfile
{
    std::string_view id;
    std::string_view displayName;
    VideoFormat format;
    ProfileUsage usage = ProfileUsage::General;
};

// Built-in catalogs. All returned spans refer to static storage and remain
// valid for the lifetime of the process. The catalogs are immutable.
[[nodiscard]] std::span<const FrameRatePreset> frameRatePresets() noexcept;
[[nodiscard]] const FrameRatePreset *
findFrameRatePreset(std::string_view id) noexcept;
[[nodiscard]] const FrameRatePreset *
findFrameRatePreset(const time::FrameRate &rate) noexcept;

// Exact "numerator/denominator fps" label for any valid rate. This is never a
// rounded authoritative value. The display label prefers a built-in preset's
// presentation name and otherwise falls back to the exact label.
[[nodiscard]] std::string
exactFrameRateLabel(const time::FrameRate &rate);
[[nodiscard]] std::string
frameRateDisplayLabel(const time::FrameRate &rate);

[[nodiscard]] std::span<const ResolutionPreset> resolutionPresets() noexcept;
[[nodiscard]] const ResolutionPreset *
findResolutionPreset(std::string_view id) noexcept;

[[nodiscard]] std::span<const VideoProfile> videoProfiles() noexcept;
[[nodiscard]] const VideoProfile *
findVideoProfile(std::string_view id) noexcept;

} // namespace keymist::core::video
