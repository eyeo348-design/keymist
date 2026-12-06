#pragma once

#include "keymist/core/errors/Result.h"

#include <compare>
#include <cstdint>

namespace keymist::core::video
{

// A positive pixel width/height pair.
//
// Dimensions are stored as 32-bit signed values so negative input can be
// rejected instead of wrapped. The pixel count is stored as a 64-bit value.
// This type answers only whether the dimensions are mathematically valid; it
// does not claim that the current GPU, renderer, or encoder can process them.
// Application capability limits live in VideoCapabilities.
//
// The default value is 0 x 0 and is invalid. Use fromDimensions() or one of the
// named factories to construct a valid resolution.
class VideoResolution final
{
public:
    constexpr VideoResolution() noexcept = default;

    // Accepts positive dimensions that fit in 32 bits. Zero, negative, and
    // out-of-range values are rejected with ErrorCode::InvalidArgument. The
    // pixel count is checked for 64-bit overflow before it is computed.
    [[nodiscard]] static core::errors::Result<VideoResolution>
    fromDimensions(std::int64_t width, std::int64_t height);

    // Common landscape resolutions.
    [[nodiscard]] static VideoResolution sd640x360();
    [[nodiscard]] static VideoResolution hd720p();
    [[nodiscard]] static VideoResolution fhd1080p();
    [[nodiscard]] static VideoResolution qhd1440p();
    [[nodiscard]] static VideoResolution uhd2160p();
    [[nodiscard]] static VideoResolution dci2k();

    // Common portrait resolutions.
    [[nodiscard]] static VideoResolution portrait360x640();
    [[nodiscard]] static VideoResolution portrait720x1280();
    [[nodiscard]] static VideoResolution portrait1080x1920();

    // Common square resolutions.
    [[nodiscard]] static VideoResolution square720();
    [[nodiscard]] static VideoResolution square1080();
    [[nodiscard]] static VideoResolution square1440();

    [[nodiscard]] constexpr std::int32_t width() const noexcept
    {
        return width_;
    }

    [[nodiscard]] constexpr std::int32_t height() const noexcept
    {
        return height_;
    }

    // Non-negative for every value, including the invalid default. The product
    // of two 32-bit dimensions always fits in 64 bits.
    [[nodiscard]] constexpr std::int64_t pixelCount() const noexcept
    {
        return pixelCount_;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        return width_ > 0 && height_ > 0;
    }

    [[nodiscard]] constexpr bool isLandscape() const noexcept
    {
        return isValid() && width_ > height_;
    }

    [[nodiscard]] constexpr bool isPortrait() const noexcept
    {
        return isValid() && width_ < height_;
    }

    [[nodiscard]] constexpr bool isSquare() const noexcept
    {
        return isValid() && width_ == height_;
    }

    friend constexpr bool operator==(const VideoResolution &lhs,
                                     const VideoResolution &rhs) noexcept =
        default;

    friend constexpr std::strong_ordering
    operator<=>(const VideoResolution &lhs,
                const VideoResolution &rhs) noexcept = default;

private:
    constexpr VideoResolution(std::int32_t width, std::int32_t height) noexcept
        : width_(width), height_(height),
          pixelCount_(static_cast<std::int64_t>(width) *
                      static_cast<std::int64_t>(height))
    {
    }

    std::int32_t width_ = 0;
    std::int32_t height_ = 0;
    std::int64_t pixelCount_ = 0;
};

} // namespace keymist::core::video
