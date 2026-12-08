#pragma once

#include "keymist/core/video/VideoFormat.h"
#include "keymist/media/MediaTypes.h"

#include <optional>

namespace keymist::media
{

// Color metadata kept separate from frame rate and resolution. The colorimetry
// reference is the existing core::video::Colorimetry profile value; matrix
// coefficients and color range are additional, independent properties.
//
// Missing values mean "not known". The model must not assume BT.709, limited
// range, or any other default when a probe did not report it. No color
// management or HDR processing is implemented.
//
// HDR is represented here only by the colorimetry profile (BT.2100 PQ or HLG).
// Static HDR mastering metadata is deferred.
struct ColorMetadata
{
    std::optional<core::video::Colorimetry> colorimetry;
    std::optional<MatrixCoefficients> matrix;
    std::optional<ColorRange> range;

    [[nodiscard]] bool hasAny() const noexcept
    {
        return colorimetry.has_value() || matrix.has_value() ||
               range.has_value();
    }

    [[nodiscard]] bool isValid() const noexcept
    {
        return (!colorimetry.has_value() ||
                core::video::isKnownColorimetry(*colorimetry)) &&
               (!matrix.has_value() || isKnownMatrixCoefficients(*matrix)) &&
               (!range.has_value() || isKnownColorRange(*range));
    }

    friend bool operator==(const ColorMetadata &lhs,
                           const ColorMetadata &rhs) = default;
};

} // namespace keymist::media
