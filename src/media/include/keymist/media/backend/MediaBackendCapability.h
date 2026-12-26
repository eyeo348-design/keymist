#pragma once

// Backend capability and availability types for the media backend abstraction.
//
// These types are deliberately Keymist-owned: no FFmpeg type and no Qt type
// appears here. Capabilities describe what a backend actually implements, not
// what it might support in the future.

#include <cstdint>
#include <string_view>

namespace keymist::media::backend
{

// How usable a backend is as a whole. A backend may be constructible yet unable
// to probe a particular file; that is reported through the probe result rather
// than here.
enum class BackendAvailability : int
{
    Unknown = 0,   // Availability has not been determined.
    Available = 1, // The backend can be instantiated and used.
    Unavailable = 2, // The backend cannot be used (for example FFmpeg is
                     // disabled in this build).
};

constexpr bool isKnownBackendAvailability(BackendAvailability value) noexcept
{
    switch (value)
    {
    case BackendAvailability::Unknown:
    case BackendAvailability::Available:
    case BackendAvailability::Unavailable:
        return true;
    }
    return false;
}

constexpr std::string_view toString(BackendAvailability value) noexcept
{
    switch (value)
    {
    case BackendAvailability::Unknown:
        return "Unknown";
    case BackendAvailability::Available:
        return "Available";
    case BackendAvailability::Unavailable:
        return "Unavailable";
    }
    return "UnknownBackendAvailability";
}

// A single capability a backend may claim. Only capabilities that are actually
// implemented are set by a backend. Future operations (decoding, preview,
// playback, audio, rendering, encoding, hardware acceleration) are documented
// here but deliberately left unset so capability checks remain honest.
enum class MediaBackendCapability : std::uint32_t
{
    None = 0,

    // Source and metadata
    Probing = 1u << 0,             // container and stream metadata probing
    ContainerInspection = 1u << 1, // container format detection
    VideoStreamInspection = 1u << 2,
    AudioStreamInspection = 1u << 3,
    SubtitleInspection = 1u << 4,
    ImageInspection = 1u << 5,

    // Future operations - not implemented by any backend in this release.
    // Deliberately unset; do not enable without a corresponding implementation.
    VideoDecoding = 1u << 16,
    AudioDecoding = 1u << 17,
    ThumbnailExtraction = 1u << 18,
    WaveformAnalysis = 1u << 19,
    Filtering = 1u << 20,
    Encoding = 1u << 21,
    HardwareDecoding = 1u << 22,
};

// A bitmask of capabilities. Use has() to test a single capability.
class MediaBackendCapabilities final
{
public:
    constexpr MediaBackendCapabilities() noexcept : bits_(0) {}
    constexpr explicit MediaBackendCapabilities(std::uint32_t bits) noexcept
        : bits_(bits)
    {
    }

    [[nodiscard]] constexpr bool has(
        MediaBackendCapability capability) const noexcept
    {
        return (bits_ & static_cast<std::uint32_t>(capability)) != 0u;
    }

    [[nodiscard]] constexpr bool none() const noexcept
    {
        return bits_ == 0u;
    }

    [[nodiscard]] constexpr std::uint32_t bits() const noexcept
    {
        return bits_;
    }

    constexpr MediaBackendCapabilities &
    operator|=(MediaBackendCapability capability) noexcept
    {
        bits_ |= static_cast<std::uint32_t>(capability);
        return *this;
    }

    [[nodiscard]] constexpr bool
    operator==(const MediaBackendCapabilities &) const noexcept = default;

private:
    std::uint32_t bits_;
};

[[nodiscard]] constexpr MediaBackendCapabilities operator|(
    MediaBackendCapabilities lhs, MediaBackendCapability rhs) noexcept
{
    lhs |= rhs;
    return lhs;
}

[[nodiscard]] constexpr bool operator==(MediaBackendCapabilities lhs,
                                        MediaBackendCapability rhs) noexcept
{
    return lhs.has(rhs);
}

} // namespace keymist::media::backend
