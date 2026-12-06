#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/video/VideoFormat.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace keymist::core::video
{

// The result of checking a configuration against declared pipeline
// capabilities. The four states keep validity, support, and missing information
// separate.
enum class CapabilityStatus : int
{
    Invalid = 0,
    Supported = 1,
    Unsupported = 2,
    Unknown = 3,
};

constexpr bool isKnownCapabilityStatus(CapabilityStatus status) noexcept
{
    switch (status)
    {
    case CapabilityStatus::Invalid:
    case CapabilityStatus::Supported:
    case CapabilityStatus::Unsupported:
    case CapabilityStatus::Unknown:
        return true;
    }

    return false;
}

constexpr std::string_view toString(CapabilityStatus status) noexcept
{
    switch (status)
    {
    case CapabilityStatus::Invalid:
        return "Invalid";
    case CapabilityStatus::Supported:
        return "Supported";
    case CapabilityStatus::Unsupported:
        return "Unsupported";
    case CapabilityStatus::Unknown:
        return "Unknown";
    }

    return "UnknownCapabilityStatus";
}

struct CapabilityAssessment
{
    CapabilityStatus status = CapabilityStatus::Unknown;
    std::string reason;

    [[nodiscard]] constexpr bool isInvalid() const noexcept
    {
        return status == CapabilityStatus::Invalid;
    }

    [[nodiscard]] constexpr bool isSupported() const noexcept
    {
        return status == CapabilityStatus::Supported;
    }

    [[nodiscard]] constexpr bool isUnsupported() const noexcept
    {
        return status == CapabilityStatus::Unsupported;
    }

    [[nodiscard]] constexpr bool isUnknown() const noexcept
    {
        return status == CapabilityStatus::Unknown;
    }

    friend bool operator==(const CapabilityAssessment &lhs,
                           const CapabilityAssessment &rhs) = default;
};

// A declared set of pipeline limits. This is application policy, not a hardware
// probe. A configuration can be mathematically valid and still be unsupported.
//
// The Keymist 0.1 defaults are deliberately conservative: 1080p-class
// dimensions, 60 fps, progressive scan, square pixels, and no HDR. Larger
// formats remain representable and valid; assess() reports them as unsupported.
class VideoCapabilities final
{
public:
    VideoCapabilities() = delete;

    [[nodiscard]] static VideoCapabilities keymist01Defaults();

    // A pipeline whose capability information is unavailable. assess() returns
    // CapabilityStatus::Unknown for valid formats.
    [[nodiscard]] static VideoCapabilities unknown();

    [[nodiscard]] static core::errors::Result<VideoCapabilities>
    fromLimits(std::int32_t maxDimension, std::int64_t maxPixelCount,
               time::FrameRate maxFrameRate, bool supportsInterlaced,
               bool supportsPsf, bool supportsNonSquarePixels,
               bool supportsHdr);

    [[nodiscard]] CapabilityAssessment assess(const VideoFormat &format) const;

    [[nodiscard]] constexpr bool isKnown() const noexcept
    {
        return known_;
    }

    [[nodiscard]] constexpr std::int32_t maxDimension() const noexcept
    {
        return maxDimension_;
    }

    [[nodiscard]] constexpr std::int64_t maxPixelCount() const noexcept
    {
        return maxPixelCount_;
    }

    [[nodiscard]] constexpr const time::FrameRate &
    maxFrameRate() const noexcept
    {
        return maxFrameRate_;
    }

    [[nodiscard]] constexpr bool supportsInterlaced() const noexcept
    {
        return supportsInterlaced_;
    }

    [[nodiscard]] constexpr bool supportsPsf() const noexcept
    {
        return supportsPsf_;
    }

    [[nodiscard]] constexpr bool supportsNonSquarePixels() const noexcept
    {
        return supportsNonSquarePixels_;
    }

    [[nodiscard]] constexpr bool supportsHdr() const noexcept
    {
        return supportsHdr_;
    }

private:
    constexpr VideoCapabilities(bool known, std::int32_t maxDimension,
                                std::int64_t maxPixelCount,
                                time::FrameRate maxFrameRate,
                                bool supportsInterlaced, bool supportsPsf,
                                bool supportsNonSquarePixels,
                                bool supportsHdr) noexcept
        : known_(known), maxDimension_(maxDimension),
          maxPixelCount_(maxPixelCount), maxFrameRate_(maxFrameRate),
          supportsInterlaced_(supportsInterlaced), supportsPsf_(supportsPsf),
          supportsNonSquarePixels_(supportsNonSquarePixels),
          supportsHdr_(supportsHdr)
    {
    }

    bool known_ = false;
    std::int32_t maxDimension_ = 0;
    std::int64_t maxPixelCount_ = 0;
    time::FrameRate maxFrameRate_{};
    bool supportsInterlaced_ = false;
    bool supportsPsf_ = false;
    bool supportsNonSquarePixels_ = false;
    bool supportsHdr_ = false;
};

} // namespace keymist::core::video
