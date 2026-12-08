#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace keymist::media
{

// Wall-clock time is used for file-system observations only. It is not editing
// time or a media timestamp, and it is never used as an identity.
using WallClockTime = std::chrono::system_clock::time_point;

// Maximum length in UTF-8 bytes for short metadata text such as a codec name,
// language tag, stream title, pixel format, or original filename.
inline constexpr std::size_t kMaxMetadataTextLength = 512;

// The broad category of a media source. A source can contain more than one kind
// of stream; this is the primary category used by the project for organization,
// not proof that a particular stream exists.
enum class MediaCategory : int
{
    Video = 0,
    Audio = 1,
    Image = 2,
    Other = 3,
    Unknown = 4,
};

constexpr bool isKnownMediaCategory(MediaCategory category) noexcept
{
    switch (category)
    {
    case MediaCategory::Video:
    case MediaCategory::Audio:
    case MediaCategory::Image:
    case MediaCategory::Other:
    case MediaCategory::Unknown:
        return true;
    }

    return false;
}

constexpr std::string_view toString(MediaCategory category) noexcept
{
    switch (category)
    {
    case MediaCategory::Video:
        return "Video";
    case MediaCategory::Audio:
        return "Audio";
    case MediaCategory::Image:
        return "Image";
    case MediaCategory::Other:
        return "Other";
    case MediaCategory::Unknown:
        return "Unknown";
    }

    return "UnknownMediaCategory";
}

// How a source can be reached. Only local files and the metadata foundations
// for the other kinds are represented; no importer or generator is implemented.
enum class MediaSourceType : int
{
    LocalFile = 0,
    ImageSequence = 1,
    Generated = 2,
    Unknown = 3,
};

constexpr bool isKnownMediaSourceType(MediaSourceType type) noexcept
{
    switch (type)
    {
    case MediaSourceType::LocalFile:
    case MediaSourceType::ImageSequence:
    case MediaSourceType::Generated:
    case MediaSourceType::Unknown:
        return true;
    }

    return false;
}

constexpr std::string_view toString(MediaSourceType type) noexcept
{
    switch (type)
    {
    case MediaSourceType::LocalFile:
        return "LocalFile";
    case MediaSourceType::ImageSequence:
        return "ImageSequence";
    case MediaSourceType::Generated:
        return "Generated";
    case MediaSourceType::Unknown:
        return "Unknown";
    }

    return "UnknownMediaSourceType";
}

// Whether a source is expected to be usable. This is explicit metadata, not a
// filesystem check. A missing or unsupported source keeps its metadata and is
// never deleted automatically.
enum class MediaAvailability : int
{
    Unknown = 0,
    Unverified = 1,
    Available = 2,
    Missing = 3,
    Offline = 4,
    Unreadable = 5,
    Unsupported = 6,
};

constexpr bool isKnownMediaAvailability(MediaAvailability availability) noexcept
{
    switch (availability)
    {
    case MediaAvailability::Unknown:
    case MediaAvailability::Unverified:
    case MediaAvailability::Available:
    case MediaAvailability::Missing:
    case MediaAvailability::Offline:
    case MediaAvailability::Unreadable:
    case MediaAvailability::Unsupported:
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
    case MediaAvailability::Unverified:
        return "Unverified";
    case MediaAvailability::Available:
        return "Available";
    case MediaAvailability::Missing:
        return "Missing";
    case MediaAvailability::Offline:
        return "Offline";
    case MediaAvailability::Unreadable:
        return "Unreadable";
    case MediaAvailability::Unsupported:
        return "Unsupported";
    }

    return "UnknownMediaAvailability";
}

// True only when the source is known to be usable. Unverified does not claim
// usability because the model never inspects the filesystem.
constexpr bool isMediaUsable(MediaAvailability availability) noexcept
{
    return availability == MediaAvailability::Available;
}

// True for states that need user or service attention. Unknown and Unverified
// are normal pre-analysis states and are not included.
constexpr bool requiresMediaAttention(MediaAvailability availability) noexcept
{
    return availability == MediaAvailability::Missing ||
           availability == MediaAvailability::Offline ||
           availability == MediaAvailability::Unreadable ||
           availability == MediaAvailability::Unsupported;
}

// The kind of elementary stream inside a container. Subtitle and Data are
// represented generically; no subtitle parser or data-stream processor exists.
enum class StreamType : int
{
    Video = 0,
    Audio = 1,
    Subtitle = 2,
    Data = 3,
    Unknown = 4,
};

constexpr bool isKnownStreamType(StreamType type) noexcept
{
    switch (type)
    {
    case StreamType::Video:
    case StreamType::Audio:
    case StreamType::Subtitle:
    case StreamType::Data:
    case StreamType::Unknown:
        return true;
    }

    return false;
}

constexpr std::string_view toString(StreamType type) noexcept
{
    switch (type)
    {
    case StreamType::Video:
        return "Video";
    case StreamType::Audio:
        return "Audio";
    case StreamType::Subtitle:
        return "Subtitle";
    case StreamType::Data:
        return "Data";
    case StreamType::Unknown:
        return "Unknown";
    }

    return "UnknownStreamType";
}

// How much of a source's technical metadata has been established. Values are
// kept separate from the metadata itself so an unknown value is never confused
// with a detected default.
enum class MetadataStatus : int
{
    Unknown = 0,
    NotAnalyzed = 1,
    Partial = 2,
    Detected = 3,
    Failed = 4,

    // The source cannot currently be analyzed because it is missing, offline,
    // unreadable, or otherwise unavailable. Existing values are preserved.
    Unavailable = 5,
};

constexpr bool isKnownMetadataStatus(MetadataStatus status) noexcept
{
    switch (status)
    {
    case MetadataStatus::Unknown:
    case MetadataStatus::NotAnalyzed:
    case MetadataStatus::Partial:
    case MetadataStatus::Detected:
    case MetadataStatus::Failed:
    case MetadataStatus::Unavailable:
        return true;
    }

    return false;
}

constexpr std::string_view toString(MetadataStatus status) noexcept
{
    switch (status)
    {
    case MetadataStatus::Unknown:
        return "Unknown";
    case MetadataStatus::NotAnalyzed:
        return "NotAnalyzed";
    case MetadataStatus::Partial:
        return "Partial";
    case MetadataStatus::Detected:
        return "Detected";
    case MetadataStatus::Failed:
        return "Failed";
    case MetadataStatus::Unavailable:
        return "Unavailable";
    }

    return "UnknownMetadataStatus";
}

enum class MatrixCoefficients : int
{
    Unknown = 0,
    Identity = 1,
    Bt601 = 2,
    Bt709 = 3,
    Bt2020NonConstant = 4,
};

constexpr bool isKnownMatrixCoefficients(MatrixCoefficients value) noexcept
{
    switch (value)
    {
    case MatrixCoefficients::Unknown:
    case MatrixCoefficients::Identity:
    case MatrixCoefficients::Bt601:
    case MatrixCoefficients::Bt709:
    case MatrixCoefficients::Bt2020NonConstant:
        return true;
    }

    return false;
}

constexpr std::string_view toString(MatrixCoefficients value) noexcept
{
    switch (value)
    {
    case MatrixCoefficients::Unknown:
        return "Unknown";
    case MatrixCoefficients::Identity:
        return "Identity";
    case MatrixCoefficients::Bt601:
        return "BT.601";
    case MatrixCoefficients::Bt709:
        return "BT.709";
    case MatrixCoefficients::Bt2020NonConstant:
        return "BT.2020 non-constant";
    }

    return "UnknownMatrixCoefficients";
}

enum class ColorRange : int
{
    Unknown = 0,
    Limited = 1,
    Full = 2,
};

constexpr bool isKnownColorRange(ColorRange value) noexcept
{
    switch (value)
    {
    case ColorRange::Unknown:
    case ColorRange::Limited:
    case ColorRange::Full:
        return true;
    }

    return false;
}

constexpr std::string_view toString(ColorRange value) noexcept
{
    switch (value)
    {
    case ColorRange::Unknown:
        return "Unknown";
    case ColorRange::Limited:
        return "Limited";
    case ColorRange::Full:
        return "Full";
    }

    return "UnknownColorRange";
}

// Speaker arrangement. Channel count alone is not enough to describe a layout,
// so the two values are stored separately.
enum class ChannelLayout : int
{
    Unknown = 0,
    Mono = 1,
    Stereo = 2,
    Layout2_1 = 3,
    Layout5_1 = 4,
    Layout7_1 = 5,
    Custom = 6,
};

constexpr bool isKnownChannelLayout(ChannelLayout value) noexcept
{
    switch (value)
    {
    case ChannelLayout::Unknown:
    case ChannelLayout::Mono:
    case ChannelLayout::Stereo:
    case ChannelLayout::Layout2_1:
    case ChannelLayout::Layout5_1:
    case ChannelLayout::Layout7_1:
    case ChannelLayout::Custom:
        return true;
    }

    return false;
}

constexpr std::string_view toString(ChannelLayout value) noexcept
{
    switch (value)
    {
    case ChannelLayout::Unknown:
        return "Unknown";
    case ChannelLayout::Mono:
        return "Mono";
    case ChannelLayout::Stereo:
        return "Stereo";
    case ChannelLayout::Layout2_1:
        return "2.1";
    case ChannelLayout::Layout5_1:
        return "5.1";
    case ChannelLayout::Layout7_1:
        return "7.1";
    case ChannelLayout::Custom:
        return "Custom";
    }

    return "UnknownChannelLayout";
}

// The expected channel count for a standard layout. Custom, Unknown, and
// unrecognized values return std::nullopt because the count must come from the
// stream metadata instead.
constexpr std::optional<std::uint16_t>
channelCountForLayout(ChannelLayout layout) noexcept
{
    switch (layout)
    {
    case ChannelLayout::Mono:
        return std::uint16_t{1};
    case ChannelLayout::Stereo:
        return std::uint16_t{2};
    case ChannelLayout::Layout2_1:
        return std::uint16_t{3};
    case ChannelLayout::Layout5_1:
        return std::uint16_t{6};
    case ChannelLayout::Layout7_1:
        return std::uint16_t{8};
    case ChannelLayout::Unknown:
    case ChannelLayout::Custom:
        return std::nullopt;
    }

    return std::nullopt;
}

// True when the layout and channel count can describe the same stream. A known
// standard layout requires the matching count; Custom and Unknown accept any
// positive count.
constexpr bool isChannelLayoutCompatible(ChannelLayout layout,
                                         std::uint16_t channelCount) noexcept
{
    const std::optional<std::uint16_t> expected = channelCountForLayout(layout);

    if (!expected.has_value())
    {
        return channelCount > 0;
    }

    return channelCount == *expected;
}

enum class ImageAlpha : int
{
    Unknown = 0,
    None = 1,
    Present = 2,
};

constexpr bool isKnownImageAlpha(ImageAlpha value) noexcept
{
    switch (value)
    {
    case ImageAlpha::Unknown:
    case ImageAlpha::None:
    case ImageAlpha::Present:
        return true;
    }

    return false;
}

constexpr std::string_view toString(ImageAlpha value) noexcept
{
    switch (value)
    {
    case ImageAlpha::Unknown:
        return "Unknown";
    case ImageAlpha::None:
        return "None";
    case ImageAlpha::Present:
        return "Present";
    }

    return "UnknownImageAlpha";
}

// Display orientation metadata only. No rotation or mirroring is applied by the
// model; a future import pipeline may interpret it.
enum class ImageOrientation : int
{
    Unknown = 0,
    Normal = 1,
    Rotate90Clockwise = 2,
    Rotate180 = 3,
    Rotate270Clockwise = 4,
    MirroredHorizontal = 5,
    MirroredVertical = 6,
};

constexpr bool isKnownImageOrientation(ImageOrientation value) noexcept
{
    switch (value)
    {
    case ImageOrientation::Unknown:
    case ImageOrientation::Normal:
    case ImageOrientation::Rotate90Clockwise:
    case ImageOrientation::Rotate180:
    case ImageOrientation::Rotate270Clockwise:
    case ImageOrientation::MirroredHorizontal:
    case ImageOrientation::MirroredVertical:
        return true;
    }

    return false;
}

constexpr std::string_view toString(ImageOrientation value) noexcept
{
    switch (value)
    {
    case ImageOrientation::Unknown:
        return "Unknown";
    case ImageOrientation::Normal:
        return "Normal";
    case ImageOrientation::Rotate90Clockwise:
        return "Rotate90Clockwise";
    case ImageOrientation::Rotate180:
        return "Rotate180";
    case ImageOrientation::Rotate270Clockwise:
        return "Rotate270Clockwise";
    case ImageOrientation::MirroredHorizontal:
        return "MirroredHorizontal";
    case ImageOrientation::MirroredVertical:
        return "MirroredVertical";
    }

    return "UnknownImageOrientation";
}

enum class AnimationStatus : int
{
    Unknown = 0,
    Static = 1,
    Animated = 2,
};

constexpr bool isKnownAnimationStatus(AnimationStatus value) noexcept
{
    switch (value)
    {
    case AnimationStatus::Unknown:
    case AnimationStatus::Static:
    case AnimationStatus::Animated:
        return true;
    }

    return false;
}

constexpr std::string_view toString(AnimationStatus value) noexcept
{
    switch (value)
    {
    case AnimationStatus::Unknown:
        return "Unknown";
    case AnimationStatus::Static:
        return "Static";
    case AnimationStatus::Animated:
        return "Animated";
    }

    return "UnknownAnimationStatus";
}

// True when text is acceptable for short media metadata. The rule is
// intentionally simple: non-empty, at most kMaxMetadataTextLength UTF-8 bytes,
// and no control characters. Comparative rules such as "trimmed" are left to
// the caller because some metadata (a title with spaces) is legitimate.
[[nodiscard]] bool isValidMetadataText(std::string_view text) noexcept;

} // namespace keymist::media
