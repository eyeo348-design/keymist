#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/types/Rational.h"

#include <compare>
#include <string_view>

namespace keymist::core::video
{

// How frames are sampled and transmitted. This is metadata only; no
// deinterlacing, field processing, or PsF conversion is implemented.
enum class ScanMode : int
{
    Progressive = 0,
    Interlaced = 1,
    Psf = 2,
};

// The order of fields in an interlaced signal. It is not applicable to
// progressive video or to a progressive segmented frame.
enum class FieldOrder : int
{
    NotApplicable = 0,
    TopFieldFirst = 1,
    BottomFieldFirst = 2,
};

constexpr bool isKnownScanMode(ScanMode mode) noexcept
{
    switch (mode)
    {
    case ScanMode::Progressive:
    case ScanMode::Interlaced:
    case ScanMode::Psf:
        return true;
    }

    return false;
}

constexpr bool isKnownFieldOrder(FieldOrder order) noexcept
{
    switch (order)
    {
    case FieldOrder::NotApplicable:
    case FieldOrder::TopFieldFirst:
    case FieldOrder::BottomFieldFirst:
        return true;
    }

    return false;
}

constexpr std::string_view toString(ScanMode mode) noexcept
{
    switch (mode)
    {
    case ScanMode::Progressive:
        return "Progressive";
    case ScanMode::Interlaced:
        return "Interlaced";
    case ScanMode::Psf:
        return "Psf";
    }

    return "UnknownScanMode";
}

constexpr std::string_view toString(FieldOrder order) noexcept
{
    switch (order)
    {
    case FieldOrder::NotApplicable:
        return "NotApplicable";
    case FieldOrder::TopFieldFirst:
        return "TopFieldFirst";
    case FieldOrder::BottomFieldFirst:
        return "BottomFieldFirst";
    }

    return "UnknownFieldOrder";
}

// A validated scan mode and field order.
//
// Progressive video requires FieldOrder::NotApplicable. Interlaced video
// requires TopFieldFirst or BottomFieldFirst. PsF carries progressive frames in
// an interlaced signal and therefore also requires NotApplicable.
//
// The default value is progressive with no field order, which is valid. Use
// create(), progressive(), interlaced(), or psf() to make the intent explicit.
class VideoScan final
{
public:
    constexpr VideoScan() noexcept = default;

    // Rejects unknown enum values and invalid mode/field-order combinations.
    [[nodiscard]] static core::errors::Result<VideoScan>
    create(ScanMode mode, FieldOrder fieldOrder);

    [[nodiscard]] static VideoScan progressive();
    [[nodiscard]] static core::errors::Result<VideoScan>
    interlaced(FieldOrder fieldOrder);
    [[nodiscard]] static VideoScan psf();

    [[nodiscard]] constexpr ScanMode mode() const noexcept
    {
        return mode_;
    }

    [[nodiscard]] constexpr FieldOrder fieldOrder() const noexcept
    {
        return fieldOrder_;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept
    {
        if (!isKnownScanMode(mode_) || !isKnownFieldOrder(fieldOrder_))
        {
            return false;
        }

        switch (mode_)
        {
        case ScanMode::Progressive:
        case ScanMode::Psf:
            return fieldOrder_ == FieldOrder::NotApplicable;
        case ScanMode::Interlaced:
            return fieldOrder_ == FieldOrder::TopFieldFirst ||
                   fieldOrder_ == FieldOrder::BottomFieldFirst;
        }

        return false;
    }

    [[nodiscard]] constexpr bool isProgressive() const noexcept
    {
        return mode_ == ScanMode::Progressive;
    }

    [[nodiscard]] constexpr bool isInterlaced() const noexcept
    {
        return mode_ == ScanMode::Interlaced;
    }

    [[nodiscard]] constexpr bool isPsf() const noexcept
    {
        return mode_ == ScanMode::Psf;
    }

    // The field rate implied by this scan mode. Progressive and PsF return the
    // frame rate; interlaced returns twice the frame rate. The result is exact.
    // Overflow and invalid inputs return ErrorCode::InvalidArgument.
    [[nodiscard]] core::errors::Result<types::Rational>
    fieldRate(const time::FrameRate &frameRate) const;

    friend constexpr bool operator==(const VideoScan &lhs,
                                     const VideoScan &rhs) noexcept = default;

    friend constexpr std::strong_ordering
    operator<=>(const VideoScan &lhs, const VideoScan &rhs) noexcept
    {
        if (const auto modeOrder = static_cast<int>(lhs.mode_) <=>
                                   static_cast<int>(rhs.mode_);
            modeOrder != 0)
        {
            return modeOrder;
        }

        return static_cast<int>(lhs.fieldOrder_) <=>
               static_cast<int>(rhs.fieldOrder_);
    }

private:
    constexpr VideoScan(ScanMode mode, FieldOrder fieldOrder) noexcept
        : mode_(mode), fieldOrder_(fieldOrder)
    {
    }

    ScanMode mode_ = ScanMode::Progressive;
    FieldOrder fieldOrder_ = FieldOrder::NotApplicable;
};

} // namespace keymist::core::video
