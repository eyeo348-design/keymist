#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/project/ProjectTypes.h"

#include <string_view>

namespace keymist::project_io::detail
{

// Stable on-disk spellings for every enum stored by the project file. They are
// intentionally independent of display strings and of the numeric values, so a
// schema never depends on compiler layout or presentation text.

[[nodiscard]] std::string_view toText(project::TrackType value) noexcept;
[[nodiscard]] std::string_view toText(project::ClipType value) noexcept;
[[nodiscard]] std::string_view toText(media::MediaCategory value) noexcept;
[[nodiscard]] std::string_view toText(media::MediaSourceType value) noexcept;
[[nodiscard]] std::string_view toText(media::MediaAvailability value) noexcept;
[[nodiscard]] std::string_view toText(media::StreamType value) noexcept;
[[nodiscard]] std::string_view toText(media::MetadataStatus value) noexcept;
[[nodiscard]] std::string_view toText(media::MatrixCoefficients value) noexcept;
[[nodiscard]] std::string_view toText(media::ColorRange value) noexcept;
[[nodiscard]] std::string_view toText(media::ChannelLayout value) noexcept;
[[nodiscard]] std::string_view toText(media::ImageAlpha value) noexcept;
[[nodiscard]] std::string_view toText(media::ImageOrientation value) noexcept;
[[nodiscard]] std::string_view toText(media::AnimationStatus value) noexcept;
[[nodiscard]] std::string_view toText(core::video::Colorimetry value) noexcept;
[[nodiscard]] std::string_view toText(core::video::FrameRateMode value) noexcept;
[[nodiscard]] std::string_view toText(core::video::ScanMode value) noexcept;
[[nodiscard]] std::string_view toText(core::video::FieldOrder value) noexcept;

[[nodiscard]] core::errors::Result<project::TrackType>
parseTrackType(std::string_view text);
[[nodiscard]] core::errors::Result<project::ClipType>
parseClipType(std::string_view text);
[[nodiscard]] core::errors::Result<media::MediaCategory>
parseMediaCategory(std::string_view text);
[[nodiscard]] core::errors::Result<media::MediaSourceType>
parseMediaSourceType(std::string_view text);
[[nodiscard]] core::errors::Result<media::MediaAvailability>
parseMediaAvailability(std::string_view text);
[[nodiscard]] core::errors::Result<media::StreamType>
parseStreamType(std::string_view text);
[[nodiscard]] core::errors::Result<media::MetadataStatus>
parseMetadataStatus(std::string_view text);
[[nodiscard]] core::errors::Result<media::MatrixCoefficients>
parseMatrixCoefficients(std::string_view text);
[[nodiscard]] core::errors::Result<media::ColorRange>
parseColorRange(std::string_view text);
[[nodiscard]] core::errors::Result<media::ChannelLayout>
parseChannelLayout(std::string_view text);
[[nodiscard]] core::errors::Result<media::ImageAlpha>
parseImageAlpha(std::string_view text);
[[nodiscard]] core::errors::Result<media::ImageOrientation>
parseImageOrientation(std::string_view text);
[[nodiscard]] core::errors::Result<media::AnimationStatus>
parseAnimationStatus(std::string_view text);
[[nodiscard]] core::errors::Result<core::video::Colorimetry>
parseColorimetry(std::string_view text);
[[nodiscard]] core::errors::Result<core::video::FrameRateMode>
parseFrameRateMode(std::string_view text);
[[nodiscard]] core::errors::Result<core::video::ScanMode>
parseScanMode(std::string_view text);
[[nodiscard]] core::errors::Result<core::video::FieldOrder>
parseFieldOrder(std::string_view text);

} // namespace keymist::project_io::detail
