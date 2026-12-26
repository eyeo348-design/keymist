#include "ProbeNormalizationSupport.h"

#include "ProbeSupport.h"

#include "keymist/core/time/TimeConversion.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/media/probe/ProbeError.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::media::probe::detail
{

namespace
{

constexpr std::size_t kMaxWarnings = 256;

bool isUsableText(std::string_view text)
{
    return !text.empty() && text != "N/A" && text != "n/a" &&
           isValidMetadataText(text);
}

std::optional<std::string> usableText(std::string_view text)
{
    if (!isUsableText(text))
    {
        return std::nullopt;
    }

    return std::string(text);
}

} // namespace

void addProbeWarning(std::vector<ProbeWarning> &warnings,
                     ProbeWarningCode code, std::string message,
                     std::optional<std::uint32_t> streamIndex)
{
    if (warnings.size() >= kMaxWarnings)
    {
        return;
    }

    ProbeWarning warning;
    warning.code = code;
    warning.message = sanitizeDiagnostic(message, 256);
    warning.streamIndex = streamIndex;
    warnings.push_back(std::move(warning));
}

ChannelLayoutParse parseProbeChannelLayout(std::string_view text,
                                           std::optional<std::uint16_t> channels)
{
    ChannelLayoutParse result;
    const std::string value = lowerAscii(trimAscii(text));

    if (value.rfind("mono", 0) == 0)
    {
        result.layout = ChannelLayout::Mono;
    }
    else if (value.rfind("stereo", 0) == 0)
    {
        result.layout = ChannelLayout::Stereo;
    }
    else if (value.rfind("2.1", 0) == 0)
    {
        result.layout = ChannelLayout::Layout2_1;
    }
    else if (value.rfind("5.1", 0) == 0)
    {
        result.layout = ChannelLayout::Layout5_1;
    }
    else if (value.rfind("7.1", 0) == 0)
    {
        result.layout = ChannelLayout::Layout7_1;
    }
    else if (!value.empty())
    {
        result.layout = ChannelLayout::Custom;
    }

    if (channels.has_value() && *channels > 0 &&
        !isChannelLayoutCompatible(result.layout, *channels))
    {
        result.layout = ChannelLayout::Custom;
        result.adjusted = true;
    }

    return result;
}

ImageAlpha imageAlphaForPixelFormat(std::string_view pixelFormat)
{
    if (pixelFormat.empty())
    {
        return ImageAlpha::Unknown;
    }

    const std::string value = lowerAscii(pixelFormat);

    const bool hasAlpha = value.rfind("rgba", 0) == 0 ||
                          value.rfind("bgra", 0) == 0 ||
                          value.rfind("argb", 0) == 0 ||
                          value.rfind("abgr", 0) == 0 ||
                          value.rfind("yuva", 0) == 0 ||
                          value.rfind("ya", 0) == 0 ||
                          value.rfind("ayuv", 0) == 0 ||
                          value.rfind("vuya", 0) == 0 ||
                          value.rfind("gbrap", 0) == 0 ||
                          value.rfind("gbra", 0) == 0;

    return hasAlpha ? ImageAlpha::Present : ImageAlpha::None;
}

bool isImageExtension(std::string_view extension)
{
    const std::string value = lowerAscii(extension);

    return value == "png" || value == "jpg" || value == "jpeg" ||
           value == "bmp" || value == "tif" || value == "tiff" ||
           value == "webp" || value == "gif" || value == "avif" ||
           value == "heic" || value == "heif" || value == "tga";
}

bool isImageFormatName(std::string_view formatName)
{
    const std::string value = lowerAscii(formatName);

    return value.find("image2") != std::string::npos ||
           value.find("png_pipe") != std::string::npos ||
           value.find("jpeg_pipe") != std::string::npos ||
           value.find("mjpeg") != std::string::npos ||
           value.find("bmp_pipe") != std::string::npos ||
           value.find("tiff_pipe") != std::string::npos ||
           value.find("webp_pipe") != std::string::npos ||
           value.find("gif") != std::string::npos;
}

std::optional<ImageOrientation>
orientationForClockwiseRotation(std::int64_t degrees)
{
    std::int64_t normalized = degrees % 360;

    if (normalized < 0)
    {
        normalized += 360;
    }

    switch (normalized)
    {
    case 0:
        return ImageOrientation::Normal;
    case 90:
        return ImageOrientation::Rotate90Clockwise;
    case 180:
        return ImageOrientation::Rotate180;
    case 270:
        return ImageOrientation::Rotate270Clockwise;
    default:
        return std::nullopt;
    }
}

std::optional<MediaFormat>
buildProbeFormat(std::string_view identifier, std::string_view longName,
                 const std::filesystem::path &path,
                 std::vector<ProbeWarning> &warnings)
{
    if (!isUsableText(identifier))
    {
        addProbeWarning(warnings, ProbeWarningCode::MissingField,
                        "container format name is missing");
        return std::nullopt;
    }

    std::string displayName(identifier);

    if (isUsableText(longName))
    {
        displayName = std::string(longName);
    }

    std::optional<std::string> extension;

    const std::filesystem::path extensionPath = path.extension();

    if (!extensionPath.empty())
    {
        std::string value = pathToUtf8(extensionPath);

        if (!value.empty() && value.front() == '.')
        {
            value.erase(value.begin());
        }

        value = lowerAscii(value);

        if (!value.empty() && isValidMetadataText(value))
        {
            extension = std::move(value);
        }
    }

    const auto format =
        MediaFormat::create(std::string(identifier), displayName, std::nullopt,
                            extension);

    if (!format)
    {
        addProbeWarning(warnings, ProbeWarningCode::InvalidField,
                        "container format metadata was rejected");
        return std::nullopt;
    }

    return format.value();
}

core::errors::Result<ProbedMedia, ProbeFailure>
assembleProbedMedia(ProbeAssemblyInput input)
{
    const ProbeNormalizationContext &context = input.context;
    std::vector<ProbeWarning> warnings = std::move(input.warnings);
    std::vector<MediaStream> streams = std::move(input.streams);
    std::vector<ProbeStreamExtras> extras = std::move(input.extras);
    std::optional<MediaFormat> format = std::move(input.format);
    std::optional<core::types::TimeValue> duration = input.duration;
    std::optional<std::uint64_t> formatSize = input.formatSize;

    if (extras.size() < streams.size())
    {
        extras.resize(streams.size());
    }

    if (!duration.has_value())
    {
        for (const MediaStream &stream : streams)
        {
            if (!stream.duration.has_value())
            {
                continue;
            }

            if (!duration.has_value() || *stream.duration > *duration)
            {
                duration = stream.duration;
            }
        }

        if (duration.has_value())
        {
            addProbeWarning(warnings, ProbeWarningCode::DurationFromStream,
                            "container duration is unavailable; the longest "
                            "stream duration was used");
        }
    }

    std::size_t effectiveVideoCount = 0;
    std::size_t videoCount = 0;
    std::size_t audioCount = 0;
    std::size_t subtitleCount = 0;
    std::size_t dataCount = 0;
    std::size_t unknownCount = 0;
    std::size_t firstVideoIndex = std::numeric_limits<std::size_t>::max();

    for (std::size_t index = 0; index < streams.size(); ++index)
    {
        const MediaStream &stream = streams[index];

        switch (stream.type)
        {
        case StreamType::Video:
            ++videoCount;

            if (!extras[index].attachedPicture)
            {
                ++effectiveVideoCount;

                if (firstVideoIndex == std::numeric_limits<std::size_t>::max())
                {
                    firstVideoIndex = index;
                }
            }

            break;
        case StreamType::Audio:
            ++audioCount;
            break;
        case StreamType::Subtitle:
            ++subtitleCount;
            break;
        case StreamType::Data:
            ++dataCount;
            break;
        case StreamType::Unknown:
            ++unknownCount;
            break;
        }
    }

    const std::string &formatName = input.formatName;

    std::string extension =
        lowerAscii(pathToUtf8(context.path.extension()));

    if (!extension.empty() && extension.front() == '.')
    {
        extension.erase(extension.begin());
    }

    const bool imageByFormat =
        isImageFormatName(formatName) || isImageExtension(extension);

    bool imageByFrameCount = false;

    if (effectiveVideoCount > 0 && audioCount == 0 &&
        firstVideoIndex != std::numeric_limits<std::size_t>::max())
    {
        const ProbeStreamExtras &videoExtras = extras[firstVideoIndex];
        imageByFrameCount = videoExtras.frameCount.has_value() &&
                            *videoExtras.frameCount == 1 &&
                            !duration.has_value();
    }

    MediaCategory category = MediaCategory::Unknown;

    if (effectiveVideoCount > 0)
    {
        category = (audioCount == 0 && (imageByFormat || imageByFrameCount))
                       ? MediaCategory::Image
                       : MediaCategory::Video;
    }
    else if (audioCount > 0)
    {
        category = MediaCategory::Audio;
    }
    else if (videoCount > 0)
    {
        // Only attached pictures were present, with no audio.
        category = MediaCategory::Image;
    }
    else if (subtitleCount > 0 || dataCount > 0 || unknownCount > 0)
    {
        category = MediaCategory::Other;
    }

    std::optional<ImageMetadata> image;

    if (category == MediaCategory::Image &&
        firstVideoIndex != std::numeric_limits<std::size_t>::max())
    {
        const MediaStream &videoStream = streams[firstVideoIndex];
        const ProbeStreamExtras &videoExtras = extras[firstVideoIndex];

        if (videoStream.video.has_value())
        {
            const VideoStreamMetadata &video = *videoStream.video;
            ImageMetadata candidate;
            candidate.resolution = video.resolution;
            candidate.pixelAspectRatio = video.pixelAspectRatio;
            candidate.bitDepth = video.bitDepth;
            candidate.color = video.color;
            candidate.orientation = videoExtras.orientation;

            if (video.pixelFormat.has_value())
            {
                candidate.alpha = imageAlphaForPixelFormat(*video.pixelFormat);
            }

            if (videoExtras.frameCount.has_value() &&
                *videoExtras.frameCount <=
                    std::numeric_limits<std::uint32_t>::max())
            {
                candidate.animation.frameCount =
                    static_cast<std::uint32_t>(*videoExtras.frameCount);
            }

            candidate.animation.duration = duration;

            if (videoExtras.frameCount.has_value())
            {
                if (*videoExtras.frameCount == 1)
                {
                    candidate.animation.status = AnimationStatus::Static;
                }
                else if (*videoExtras.frameCount > 1)
                {
                    candidate.animation.status = AnimationStatus::Animated;
                }
            }

            if (candidate.isValid())
            {
                image = std::move(candidate);
            }
            else
            {
                addProbeWarning(warnings, ProbeWarningCode::InvalidField,
                                "image metadata was rejected");
            }
        }
    }

    if (category == MediaCategory::Unknown)
    {
        addProbeWarning(warnings, ProbeWarningCode::MetadataIncomplete,
                        "the primary media category could not be established");
    }

    MetadataStatus status = MetadataStatus::Detected;

    if (category == MediaCategory::Unknown || !format.has_value() ||
        !warnings.empty())
    {
        status = MetadataStatus::Partial;
    }

    for (const MediaStream &stream : streams)
    {
        if (stream.status == MetadataStatus::Partial)
        {
            status = MetadataStatus::Partial;
            break;
        }
    }

    ProbedMedia media;
    media.category = category;
    media.format = std::move(format);
    media.duration = duration;
    media.image = std::move(image);
    media.streams = std::move(streams);
    media.status = status;
    media.warnings = std::move(warnings);
    media.provenance.backendIdentifier = context.backendIdentifier;
    media.provenance.backendVersion = context.backendVersion;
    media.provenance.depth = context.depth;
    media.provenance.probedAt = context.probedAt;

    media.fileIdentity = context.fileIdentity;

    if (!media.fileIdentity.sizeBytes.has_value() &&
        formatSize.has_value() && *formatSize > 0)
    {
        media.fileIdentity.sizeBytes = *formatSize;
    }

    return core::errors::Result<ProbedMedia, ProbeFailure>::success(
        std::move(media));
}

} // namespace keymist::media::probe::detail
