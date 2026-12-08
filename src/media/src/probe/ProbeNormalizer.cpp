#include "keymist/media/probe/ProbeNormalizer.h"

#include "ProbeSupport.h"

#include "keymist/core/time/FrameRate.h"
#include "keymist/core/time/SampleRate.h"
#include "keymist/core/time/TimeConversion.h"
#include "keymist/core/time/Timebase.h"
#include "keymist/core/types/Rational.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/video/AspectRatio.h"
#include "keymist/core/video/ScanMode.h"
#include "keymist/core/video/VideoResolution.h"
#include "keymist/media/MediaFormat.h"
#include "keymist/media/probe/ProbeJson.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keymist::media::probe
{

namespace
{

using core::errors::Result;
using core::time::FrameRate;
using core::time::SampleRate;
using core::time::Timebase;
using core::types::TimeRange;
using core::types::TimeValue;

constexpr std::int64_t kProjectTicksPerSecond = 240000;
constexpr std::size_t kMaxWarnings = 256;

struct StreamExtras
{
    std::optional<std::uint64_t> frameCount;
    ImageOrientation orientation = ImageOrientation::Unknown;
    bool attachedPicture = false;
};

struct TimeParse
{
    TimeValue value;
    bool inexact = false;
};

struct ChannelLayoutParse
{
    ChannelLayout layout = ChannelLayout::Unknown;
    bool adjusted = false;
};

void addWarning(std::vector<ProbeWarning> &warnings, ProbeWarningCode code,
                std::string message,
                std::optional<std::uint32_t> streamIndex = std::nullopt)
{
    if (warnings.size() >= kMaxWarnings)
    {
        return;
    }

    ProbeWarning warning;
    warning.code = code;
    warning.message = detail::sanitizeDiagnostic(message, 256);
    warning.streamIndex = streamIndex;
    warnings.push_back(std::move(warning));
}

std::optional<std::string> scalarMember(const JsonValue &object,
                                        std::string_view name)
{
    const JsonValue *value = object.find(name);

    if (value == nullptr)
    {
        return std::nullopt;
    }

    if (value->isString() || value->isNumber())
    {
        return value->text();
    }

    if (value->isBool())
    {
        return value->boolValue() ? std::string("1") : std::string("0");
    }

    return std::nullopt;
}

std::optional<std::string> stringMember(const JsonValue &object,
                                        std::string_view name)
{
    const JsonValue *value = object.find(name);

    if (value != nullptr && value->isString())
    {
        return value->text();
    }

    return std::nullopt;
}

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

std::optional<std::uint64_t> uintMember(const JsonValue &object,
                                        std::string_view name)
{
    const std::optional<std::string> text = scalarMember(object, name);

    if (!text.has_value())
    {
        return std::nullopt;
    }

    return detail::parseUnsigned(detail::trimAscii(*text));
}

std::optional<std::int64_t> intMember(const JsonValue &object,
                                      std::string_view name)
{
    const std::optional<std::string> text = scalarMember(object, name);

    if (!text.has_value())
    {
        return std::nullopt;
    }

    return detail::parseSigned(detail::trimAscii(*text));
}

std::optional<std::uint64_t> powerOfTen(std::size_t exponent)
{
    std::uint64_t result = 1;

    for (std::size_t index = 0; index < exponent; ++index)
    {
        if (result > std::numeric_limits<std::uint64_t>::max() / 10u)
        {
            return std::nullopt;
        }

        result *= 10u;
    }

    return result;
}

// Converts a decimal seconds string into Keymist's exact 240 kHz editing time.
// Plain decimals are converted exactly when the resulting fraction is
// representable; otherwise the nearest tick is returned and `inexact` is set.
// Exponent notation is accepted but always marked inexact because it falls back
// to a double.
std::optional<TimeParse> parseSeconds(std::string_view text)
{
    const std::string trimmed = detail::trimAscii(text);

    if (trimmed.empty() || trimmed == "N/A" || trimmed == "n/a")
    {
        return std::nullopt;
    }

    std::size_t position = 0;
    bool negative = false;

    if (trimmed[position] == '+' || trimmed[position] == '-')
    {
        negative = trimmed[position] == '-';
        ++position;
    }

    std::uint64_t integerPart = 0;
    std::size_t integerDigits = 0;

    while (position < trimmed.size() && trimmed[position] >= '0' &&
           trimmed[position] <= '9')
    {
        const std::uint64_t digit =
            static_cast<std::uint64_t>(trimmed[position] - '0');

        if (integerPart >
            (std::numeric_limits<std::uint64_t>::max() - digit) / 10u)
        {
            return std::nullopt;
        }

        integerPart = integerPart * 10u + digit;
        ++integerDigits;
        ++position;
    }

    std::uint64_t fraction = 0;
    std::size_t fractionDigits = 0;

    if (position < trimmed.size() && trimmed[position] == '.')
    {
        ++position;

        while (position < trimmed.size() && trimmed[position] >= '0' &&
               trimmed[position] <= '9')
        {
            if (fractionDigits >= 18)
            {
                return std::nullopt;
            }

            fraction = fraction * 10u +
                       static_cast<std::uint64_t>(trimmed[position] - '0');
            ++fractionDigits;
            ++position;
        }
    }

    if (integerDigits == 0 && fractionDigits == 0)
    {
        return std::nullopt;
    }

    bool hasExponent = false;
    int exponent = 0;

    if (position < trimmed.size() &&
        (trimmed[position] == 'e' || trimmed[position] == 'E'))
    {
        hasExponent = true;
        ++position;
        bool exponentNegative = false;

        if (position < trimmed.size() &&
            (trimmed[position] == '+' || trimmed[position] == '-'))
        {
            exponentNegative = trimmed[position] == '-';
            ++position;
        }

        if (position >= trimmed.size() || trimmed[position] < '0' ||
            trimmed[position] > '9')
        {
            return std::nullopt;
        }

        while (position < trimmed.size() && trimmed[position] >= '0' &&
               trimmed[position] <= '9')
        {
            if (exponent > 18)
            {
                return std::nullopt;
            }

            exponent = exponent * 10 + (trimmed[position] - '0');
            ++position;
        }

        if (exponentNegative)
        {
            exponent = -exponent;
        }
    }

    if (position != trimmed.size())
    {
        return std::nullopt;
    }

    if (hasExponent && exponent != 0)
    {
        const std::optional<double> value = detail::parseFiniteDouble(trimmed);

        if (!value.has_value())
        {
            return std::nullopt;
        }

        const double ticks = *value * static_cast<double>(kProjectTicksPerSecond);

        if (!std::isfinite(ticks) ||
            ticks > static_cast<double>(std::numeric_limits<std::int64_t>::max()) ||
            ticks < static_cast<double>(std::numeric_limits<std::int64_t>::min()))
        {
            return std::nullopt;
        }

        return TimeParse{TimeValue::fromTicks(static_cast<std::int64_t>(
                             std::llround(ticks))),
                         true};
    }

    const std::optional<std::uint64_t> denominator =
        powerOfTen(fractionDigits);

    if (!denominator.has_value() || *denominator == 0)
    {
        return std::nullopt;
    }

    if (integerPart >
        (std::numeric_limits<std::uint64_t>::max() - fraction) / *denominator)
    {
        return std::nullopt;
    }

    std::uint64_t numerator = integerPart * *denominator + fraction;

    if (numerator == 0)
    {
        return TimeParse{TimeValue{}, false};
    }

    const std::uint64_t divisor = std::gcd(numerator, *denominator);
    numerator /= divisor;
    const std::uint64_t reducedDenominator = *denominator / divisor;

    if (numerator > static_cast<std::uint64_t>(
                        std::numeric_limits<std::int64_t>::max()) /
                        static_cast<std::uint64_t>(kProjectTicksPerSecond))
    {
        return std::nullopt;
    }

    const std::uint64_t product =
        numerator * static_cast<std::uint64_t>(kProjectTicksPerSecond);
    std::uint64_t ticks = product / reducedDenominator;
    const std::uint64_t remainder = product % reducedDenominator;
    const bool inexact = remainder != 0;

    if (inexact && remainder * 2u >= reducedDenominator)
    {
        ++ticks;
    }

    if (ticks > static_cast<std::uint64_t>(
                    std::numeric_limits<std::int64_t>::max()))
    {
        return std::nullopt;
    }

    std::int64_t signedTicks = static_cast<std::int64_t>(ticks);

    if (negative)
    {
        signedTicks = -signedTicks;
    }

    return TimeParse{TimeValue::fromTicks(signedTicks), inexact};
}

std::optional<std::int32_t> parseInt32(std::string_view text)
{
    const std::optional<std::int64_t> value =
        detail::parseSigned(detail::trimAscii(text));

    if (!value.has_value() ||
        *value < std::numeric_limits<std::int32_t>::min() ||
        *value > std::numeric_limits<std::int32_t>::max())
    {
        return std::nullopt;
    }

    return static_cast<std::int32_t>(*value);
}

struct RationalParts
{
    std::int64_t numerator = 0;
    std::int64_t denominator = 0;
};

std::optional<RationalParts> parseRationalParts(std::string_view text)
{
    const std::string trimmed = detail::trimAscii(text);

    if (trimmed.empty() || trimmed == "N/A" || trimmed == "n/a")
    {
        return std::nullopt;
    }

    const std::size_t separator = trimmed.find_first_of("/:");

    if (separator == std::string::npos)
    {
        const std::optional<std::int64_t> value =
            detail::parseSigned(trimmed);

        if (!value.has_value())
        {
            return std::nullopt;
        }

        return RationalParts{*value, 1};
    }

    const std::optional<std::int64_t> numerator =
        detail::parseSigned(detail::trimAscii(trimmed.substr(0, separator)));
    const std::optional<std::int64_t> denominator = detail::parseSigned(
        detail::trimAscii(trimmed.substr(separator + 1)));

    if (!numerator.has_value() || !denominator.has_value())
    {
        return std::nullopt;
    }

    return RationalParts{*numerator, *denominator};
}

std::optional<FrameRate> parseFrameRate(std::string_view text)
{
    const std::optional<RationalParts> parts = parseRationalParts(text);

    if (!parts.has_value() || parts->numerator <= 0 ||
        parts->denominator <= 0 ||
        parts->numerator > std::numeric_limits<std::int32_t>::max() ||
        parts->denominator > std::numeric_limits<std::int32_t>::max())
    {
        return std::nullopt;
    }

    const auto result = FrameRate::fromFraction(
        static_cast<std::int32_t>(parts->numerator),
        static_cast<std::int32_t>(parts->denominator));

    return result ? std::optional<FrameRate>(result.value()) : std::nullopt;
}

std::optional<Timebase> parseTimebase(std::string_view text)
{
    const std::optional<RationalParts> parts = parseRationalParts(text);

    if (!parts.has_value() || parts->numerator <= 0 ||
        parts->denominator <= 0 ||
        parts->numerator > std::numeric_limits<std::int32_t>::max() ||
        parts->denominator > std::numeric_limits<std::int32_t>::max())
    {
        return std::nullopt;
    }

    const auto rational = core::types::Rational::fromFraction(
        static_cast<std::int32_t>(parts->numerator),
        static_cast<std::int32_t>(parts->denominator));

    if (!rational)
    {
        return std::nullopt;
    }

    const auto timebase = Timebase::fromSecondsPerTick(rational.value());
    return timebase ? std::optional<Timebase>(timebase.value()) : std::nullopt;
}

std::optional<core::video::PixelAspectRatio>
parsePixelAspectRatio(std::string_view text)
{
    const std::optional<RationalParts> parts = parseRationalParts(text);

    if (!parts.has_value() || parts->numerator <= 0 ||
        parts->denominator <= 0 ||
        parts->numerator > std::numeric_limits<std::int32_t>::max() ||
        parts->denominator > std::numeric_limits<std::int32_t>::max())
    {
        return std::nullopt;
    }

    const auto result = core::video::PixelAspectRatio::fromFraction(
        static_cast<std::int32_t>(parts->numerator),
        static_cast<std::int32_t>(parts->denominator));

    return result ? std::optional<core::video::PixelAspectRatio>(result.value())
                  : std::nullopt;
}

std::optional<core::video::VideoResolution>
parseResolution(const JsonValue &object)
{
    const std::optional<std::uint64_t> width = uintMember(object, "width");
    const std::optional<std::uint64_t> height = uintMember(object, "height");

    if (!width.has_value() || !height.has_value() || *width == 0 ||
        *height == 0 ||
        *width > static_cast<std::uint64_t>(
                      std::numeric_limits<std::int32_t>::max()) ||
        *height > static_cast<std::uint64_t>(
                       std::numeric_limits<std::int32_t>::max()))
    {
        return std::nullopt;
    }

    const auto result = core::video::VideoResolution::fromDimensions(
        static_cast<std::int32_t>(*width),
        static_cast<std::int32_t>(*height));

    return result ? std::optional<core::video::VideoResolution>(result.value())
                  : std::nullopt;
}

std::optional<core::video::VideoScan>
parseScan(std::string_view text)
{
    const std::string value = detail::lowerAscii(detail::trimAscii(text));

    if (value == "progressive")
    {
        return core::video::VideoScan::progressive();
    }

    if (value == "tt")
    {
        return core::video::VideoScan::interlaced(
            core::video::FieldOrder::TopFieldFirst)
            .valueOr(core::video::VideoScan{});
    }

    if (value == "bb")
    {
        return core::video::VideoScan::interlaced(
            core::video::FieldOrder::BottomFieldFirst)
            .valueOr(core::video::VideoScan{});
    }

    return std::nullopt;
}

ColorMetadata parseColor(const JsonValue &object)
{
    ColorMetadata color;

    if (const std::optional<std::string> space =
            scalarMember(object, "color_space");
        space.has_value())
    {
        const std::string value = detail::lowerAscii(detail::trimAscii(*space));

        if (value == "bt709")
        {
            color.matrix = MatrixCoefficients::Bt709;
        }
        else if (value == "bt470bg" || value == "smpte170m" ||
                 value == "bt601")
        {
            color.matrix = MatrixCoefficients::Bt601;
        }
        else if (value == "bt2020nc" || value == "bt2020c")
        {
            color.matrix = MatrixCoefficients::Bt2020NonConstant;
        }
        else if (value == "gbr")
        {
            color.matrix = MatrixCoefficients::Identity;
        }
    }

    if (const std::optional<std::string> range =
            scalarMember(object, "color_range");
        range.has_value())
    {
        const std::string value = detail::lowerAscii(detail::trimAscii(*range));

        if (value == "tv" || value == "mpeg" || value == "limited")
        {
            color.range = ColorRange::Limited;
        }
        else if (value == "pc" || value == "jpeg" || value == "full")
        {
            color.range = ColorRange::Full;
        }
    }

    const std::optional<std::string> primaries =
        scalarMember(object, "color_primaries");
    const std::optional<std::string> transfer =
        scalarMember(object, "color_transfer");

    const std::string primariesValue =
        primaries.has_value()
            ? detail::lowerAscii(detail::trimAscii(*primaries))
            : std::string();
    const std::string transferValue =
        transfer.has_value() ? detail::lowerAscii(detail::trimAscii(*transfer))
                             : std::string();

    if (primariesValue == "bt2020" &&
        (transferValue == "smpte2084" || transferValue == "pq"))
    {
        color.colorimetry = core::video::Colorimetry::Bt2100Pq;
    }
    else if (primariesValue == "bt2020" &&
             (transferValue == "arib-std-b67" || transferValue == "hlg"))
    {
        color.colorimetry = core::video::Colorimetry::Bt2100Hlg;
    }
    else if (primariesValue == "bt2020")
    {
        color.colorimetry = core::video::Colorimetry::Bt2020;
    }
    else if (primariesValue == "bt709")
    {
        color.colorimetry = core::video::Colorimetry::Bt709;
    }
    else if (transferValue == "bt709")
    {
        color.colorimetry = core::video::Colorimetry::Bt709;
    }

    return color;
}

ChannelLayoutParse parseChannelLayout(std::string_view text,
                                      std::optional<std::uint16_t> channels)
{
    ChannelLayoutParse result;
    const std::string value = detail::lowerAscii(detail::trimAscii(text));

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

std::optional<ImageOrientation> parseRotation(std::int64_t degrees)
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

std::optional<std::uint16_t> parseBitDepth(const JsonValue &object)
{
    const std::optional<std::uint64_t> raw =
        uintMember(object, "bits_per_raw_sample")
            .has_value()
            ? uintMember(object, "bits_per_raw_sample")
            : uintMember(object, "bits_per_sample");

    if (!raw.has_value() || *raw == 0 || *raw > 64)
    {
        return std::nullopt;
    }

    return static_cast<std::uint16_t>(*raw);
}

std::optional<TimeValue> streamDuration(const JsonValue &object,
                                        bool &inexact)
{
    inexact = false;

    if (const std::optional<std::string> duration =
            scalarMember(object, "duration");
        duration.has_value())
    {
        const std::optional<TimeParse> parsed = parseSeconds(*duration);

        if (parsed.has_value() && !parsed->value.isNegative())
        {
            inexact = parsed->inexact;
            return parsed->value;
        }
    }

    const std::optional<std::int64_t> durationTicks =
        intMember(object, "duration_ts");
    const std::optional<std::string> timebaseText =
        scalarMember(object, "time_base");

    if (durationTicks.has_value() && *durationTicks >= 0 &&
        timebaseText.has_value())
    {
        const std::optional<Timebase> timebase = parseTimebase(*timebaseText);

        if (timebase.has_value())
        {
            const auto converted = core::time::convertTicks(
                *durationTicks, *timebase, Timebase::project(),
                core::time::RoundingPolicy::Nearest);

            if (converted && converted.value() >= 0)
            {
                return TimeValue::fromTicks(converted.value());
            }
        }
    }

    return std::nullopt;
}

std::optional<TimeRange> streamTimeRange(const JsonValue &object,
                                         const std::optional<TimeValue> &duration)
{
    if (!duration.has_value())
    {
        return std::nullopt;
    }

    const std::optional<std::string> startText =
        scalarMember(object, "start_time");

    if (!startText.has_value())
    {
        return std::nullopt;
    }

    const std::optional<TimeParse> start = parseSeconds(*startText);

    if (!start.has_value())
    {
        return std::nullopt;
    }

    const auto range =
        TimeRange::fromStartAndDuration(start->value, *duration);

    return range ? std::optional<TimeRange>(range.value()) : std::nullopt;
}

std::optional<std::uint64_t> streamBitrate(const JsonValue &object)
{
    const std::optional<std::uint64_t> bitrate =
        uintMember(object, "bit_rate");

    if (!bitrate.has_value() || *bitrate == 0)
    {
        return std::nullopt;
    }

    return bitrate;
}

std::optional<ImageOrientation> streamOrientation(const JsonValue &object)
{
    const JsonValue *tags = object.find("tags");

    if (tags != nullptr && tags->isObject())
    {
        if (const std::optional<std::string> rotateText =
                scalarMember(*tags, "rotate");
            rotateText.has_value())
        {
            if (const std::optional<std::int64_t> rotate =
                    detail::parseSigned(detail::trimAscii(*rotateText));
                rotate.has_value())
            {
                if (const std::optional<ImageOrientation> orientation =
                        parseRotation(*rotate);
                    orientation.has_value())
                {
                    return orientation;
                }
            }
        }
    }

    // ffprobe exposes a display matrix through side_data_list. Its rotation
    // value is counter-clockwise, so negate it to obtain clockwise orientation.
    const JsonValue *sideData = object.find("side_data_list");

    if (sideData != nullptr && sideData->isArray())
    {
        for (const JsonValue &entry : sideData->elements())
        {
            if (!entry.isObject())
            {
                continue;
            }

            if (const std::optional<std::int64_t> rotation =
                    intMember(entry, "rotation");
                rotation.has_value())
            {
                return parseRotation(-*rotation);
            }
        }
    }

    return std::nullopt;
}

ImageAlpha imageAlphaForPixelFormat(std::string_view pixelFormat)
{
    if (pixelFormat.empty())
    {
        return ImageAlpha::Unknown;
    }

    const std::string value = detail::lowerAscii(pixelFormat);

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
    const std::string value = detail::lowerAscii(extension);

    return value == "png" || value == "jpg" || value == "jpeg" ||
           value == "bmp" || value == "tif" || value == "tiff" ||
           value == "webp" || value == "gif" || value == "avif" ||
           value == "heic" || value == "heif" || value == "tga";
}

bool isImageFormatName(std::string_view formatName)
{
    const std::string value = detail::lowerAscii(formatName);

    return value.find("image2") != std::string::npos ||
           value.find("png_pipe") != std::string::npos ||
           value.find("jpeg_pipe") != std::string::npos ||
           value.find("mjpeg") != std::string::npos ||
           value.find("bmp_pipe") != std::string::npos ||
           value.find("tiff_pipe") != std::string::npos ||
           value.find("webp_pipe") != std::string::npos ||
           value.find("gif") != std::string::npos;
}

Result<MediaStream, ProbeFailure> normalizeStream(
    const JsonValue &object, std::uint32_t index,
    const ProbeNormalizationContext &context,
    std::vector<ProbeWarning> &warnings, StreamExtras &extras)
{
    MediaStream stream;
    stream.index = index;
    stream.status = MetadataStatus::Detected;

    const std::optional<std::string> codecType =
        scalarMember(object, "codec_type");
    const std::string typeValue =
        codecType.has_value() ? detail::lowerAscii(*codecType) : std::string();

    if (typeValue == "video")
    {
        stream.type = StreamType::Video;
    }
    else if (typeValue == "audio")
    {
        stream.type = StreamType::Audio;
    }
    else if (typeValue == "subtitle")
    {
        stream.type = StreamType::Subtitle;
    }
    else if (typeValue == "data")
    {
        stream.type = StreamType::Data;
    }
    else
    {
        stream.type = StreamType::Unknown;
        stream.status = MetadataStatus::Partial;
        addWarning(warnings, ProbeWarningCode::UnknownStreamType,
                   "stream codec_type is missing or unknown; the stream is "
                   "represented as Unknown",
                   index);
    }

    if (const std::optional<std::string> codecName =
            scalarMember(object, "codec_name");
        codecName.has_value() && isUsableText(*codecName))
    {
        std::string displayName = *codecName;

        if (const std::optional<std::string> longName =
                scalarMember(object, "codec_long_name");
            longName.has_value() && isUsableText(*longName))
        {
            displayName = *longName;
        }

        const auto codec = CodecInfo::create(*codecName, displayName);

        if (codec)
        {
            stream.codec = codec.value();
        }
        else
        {
            addWarning(warnings, ProbeWarningCode::InvalidField,
                       "codec identity was rejected", index);
        }
    }
    else
    {
        stream.status = MetadataStatus::Partial;
    }

    if (const JsonValue *tags = object.find("tags");
        tags != nullptr && tags->isObject())
    {
        if (const std::optional<std::string> language =
                scalarMember(*tags, "language");
            language.has_value())
        {
            if (const std::optional<std::string> value = usableText(*language);
                value.has_value())
            {
                stream.language = value;
            }
            else
            {
                addWarning(warnings, ProbeWarningCode::InvalidField,
                           "stream language was rejected", index);
            }
        }

        if (const std::optional<std::string> title =
                scalarMember(*tags, "title");
            title.has_value())
        {
            if (const std::optional<std::string> value = usableText(*title);
                value.has_value())
            {
                stream.title = value;
            }
            else
            {
                addWarning(warnings, ProbeWarningCode::InvalidField,
                           "stream title was rejected", index);
            }
        }
    }

    bool durationInexact = false;
    stream.duration = streamDuration(object, durationInexact);

    if (durationInexact)
    {
        addWarning(warnings, ProbeWarningCode::InexactTime,
                   "stream duration was rounded to the nearest 1/240000 "
                   "second tick",
                   index);
    }

    stream.bitrateBitsPerSecond = streamBitrate(object);

    const JsonValue *disposition = object.find("disposition");

    if (disposition != nullptr && disposition->isObject())
    {
        const std::optional<std::uint64_t> attached =
            uintMember(*disposition, "attached_pic");
        extras.attachedPicture = attached.has_value() && *attached != 0;
    }

    switch (stream.type)
    {
    case StreamType::Video:
    {
        VideoStreamMetadata video;

        video.resolution = parseResolution(object);

        if (const std::optional<std::string> rate =
                scalarMember(object, "r_frame_rate");
            rate.has_value())
        {
            video.nominalFrameRate = parseFrameRate(*rate);
        }

        if (const std::optional<std::string> rate =
                scalarMember(object, "avg_frame_rate");
            rate.has_value())
        {
            video.averageFrameRate = parseFrameRate(*rate);
        }

        if (video.nominalFrameRate.has_value() &&
            video.averageFrameRate.has_value())
        {
            video.frameRateMode =
                *video.nominalFrameRate == *video.averageFrameRate
                    ? core::video::FrameRateMode::Constant
                    : core::video::FrameRateMode::Variable;
        }
        else
        {
            video.frameRateMode = core::video::FrameRateMode::Unknown;
        }

        if (const std::optional<std::string> timebase =
                scalarMember(object, "time_base");
            timebase.has_value())
        {
            video.timebase = parseTimebase(*timebase);
        }

        if (const std::optional<std::string> fieldOrder =
                scalarMember(object, "field_order");
            fieldOrder.has_value())
        {
            video.scan = parseScan(*fieldOrder);
        }

        if (const std::optional<std::string> aspect =
                scalarMember(object, "sample_aspect_ratio");
            aspect.has_value())
        {
            video.pixelAspectRatio = parsePixelAspectRatio(*aspect);
        }

        video.color = parseColor(object);
        video.bitDepth = parseBitDepth(object);

        if (const std::optional<std::string> pixelFormat =
                scalarMember(object, "pix_fmt");
            pixelFormat.has_value() && isUsableText(*pixelFormat))
        {
            video.pixelFormat = *pixelFormat;
        }

        video.bitrateBitsPerSecond = stream.bitrateBitsPerSecond;
        video.duration = stream.duration;
        video.timestampRange = streamTimeRange(object, stream.duration);

        if (!video.resolution.has_value() ||
            (!video.nominalFrameRate.has_value() &&
             !video.averageFrameRate.has_value()) ||
            !video.timebase.has_value() || !stream.codec.has_value())
        {
            stream.status = MetadataStatus::Partial;
        }

        if (video.isValid())
        {
            stream.video = std::move(video);
        }
        else
        {
            return Result<MediaStream, ProbeFailure>::failure(makeProbeFailure(
                ProbeFailureKind::InvalidOutput, context.path,
                "Video stream metadata is invalid",
                "the normalized video stream failed its own invariants", index));
        }

        if (stream.video.has_value())
        {
            extras.frameCount = uintMember(object, "nb_frames");
            extras.orientation =
                streamOrientation(object).value_or(ImageOrientation::Unknown);
        }

        break;
    }
    case StreamType::Audio:
    {
        AudioStreamMetadata audio;

        if (const std::optional<std::uint64_t> rate =
                uintMember(object, "sample_rate");
            rate.has_value() && *rate > 0 &&
            *rate <= static_cast<std::uint64_t>(
                         std::numeric_limits<std::int32_t>::max()))
        {
            const auto sampleRate =
                SampleRate::fromHertz(static_cast<std::int32_t>(*rate));

            if (sampleRate)
            {
                audio.sampleRate = sampleRate.value();
            }
        }

        std::optional<std::uint16_t> channels;

        if (const std::optional<std::uint64_t> count =
                uintMember(object, "channels");
            count.has_value() && *count > 0 &&
            *count <= std::numeric_limits<std::uint16_t>::max())
        {
            channels = static_cast<std::uint16_t>(*count);
            audio.channelCount = channels;
        }

        std::string layoutText;

        if (const std::optional<std::string> layout =
                scalarMember(object, "channel_layout");
            layout.has_value())
        {
            layoutText = *layout;
        }

        const ChannelLayoutParse layout = parseChannelLayout(layoutText, channels);
        audio.channelLayout = layout.layout;

        if (layout.adjusted)
        {
            addWarning(warnings, ProbeWarningCode::UnsupportedValue,
                       "channel layout did not match the reported channel "
                       "count; it was represented as Custom",
                       index);
        }

        audio.bitDepth = parseBitDepth(object);

        if (const std::optional<std::string> sampleFormat =
                scalarMember(object, "sample_fmt");
            sampleFormat.has_value() && isUsableText(*sampleFormat))
        {
            audio.sampleFormat = *sampleFormat;
        }

        audio.bitrateBitsPerSecond = stream.bitrateBitsPerSecond;
        audio.duration = stream.duration;

        if (const std::optional<std::string> timebase =
                scalarMember(object, "time_base");
            timebase.has_value())
        {
            audio.timebase = parseTimebase(*timebase);
        }

        if (!audio.sampleRate.has_value() || !audio.channelCount.has_value() ||
            !stream.codec.has_value())
        {
            stream.status = MetadataStatus::Partial;
        }

        if (audio.isValid())
        {
            stream.audio = std::move(audio);
        }
        else
        {
            return Result<MediaStream, ProbeFailure>::failure(makeProbeFailure(
                ProbeFailureKind::InvalidOutput, context.path,
                "Audio stream metadata is invalid",
                "the normalized audio stream failed its own invariants", index));
        }

        break;
    }
    case StreamType::Subtitle:
    case StreamType::Data:
    case StreamType::Unknown:
        if (!stream.codec.has_value())
        {
            stream.status = MetadataStatus::Partial;
        }

        break;
    }

    if (!stream.isValid())
    {
        return Result<MediaStream, ProbeFailure>::failure(makeProbeFailure(
            ProbeFailureKind::InvalidOutput, context.path,
            "Stream metadata is invalid",
            "the normalized stream failed its own invariants", index));
    }

    return Result<MediaStream, ProbeFailure>::success(std::move(stream));
}

ProbeFailureKind classifyErrorObject(std::string_view message)
{
    const std::string text = detail::lowerAscii(message);

    if (text.find("no such file") != std::string::npos)
    {
        return ProbeFailureKind::FileNotFound;
    }

    if (text.find("permission denied") != std::string::npos)
    {
        return ProbeFailureKind::AccessDenied;
    }

    if (text.find("does not contain any stream") != std::string::npos ||
        text.find("no streams") != std::string::npos)
    {
        return ProbeFailureKind::NoStreams;
    }

    if (text.find("unsupported") != std::string::npos)
    {
        return ProbeFailureKind::UnsupportedFormat;
    }

    if (text.find("truncated") != std::string::npos ||
        text.find("partial") != std::string::npos)
    {
        return ProbeFailureKind::TruncatedMedia;
    }

    return ProbeFailureKind::CorruptMedia;
}

std::optional<MediaFormat> buildFormat(const JsonValue &formatObject,
                                       const ProbeNormalizationContext &context,
                                       std::vector<ProbeWarning> &warnings)
{
    const std::optional<std::string> identifier =
        scalarMember(formatObject, "format_name");
    const std::optional<std::string> longName =
        scalarMember(formatObject, "format_long_name");

    if (!identifier.has_value() || !isUsableText(*identifier))
    {
        addWarning(warnings, ProbeWarningCode::MissingField,
                   "container format name is missing");
        return std::nullopt;
    }

    std::string displayName = *identifier;

    if (longName.has_value() && isUsableText(*longName))
    {
        displayName = *longName;
    }

    std::optional<std::string> extension;

    const std::filesystem::path extensionPath = context.path.extension();

    if (!extensionPath.empty())
    {
        std::string value = detail::pathToUtf8(extensionPath);

        if (!value.empty() && value.front() == '.')
        {
            value.erase(value.begin());
        }

        value = detail::lowerAscii(value);

        if (!value.empty() && isValidMetadataText(value))
        {
            extension = std::move(value);
        }
    }

    const auto format =
        MediaFormat::create(*identifier, displayName, std::nullopt, extension);

    if (!format)
    {
        addWarning(warnings, ProbeWarningCode::InvalidField,
                   "container format metadata was rejected");
        return std::nullopt;
    }

    return format.value();
}

} // namespace

Result<ProbedMedia, ProbeFailure>
normalizeFfprobeJson(std::string_view json,
                     const ProbeNormalizationContext &context)
{
    if (json.empty())
    {
        return Result<ProbedMedia, ProbeFailure>::failure(makeProbeFailure(
            ProbeFailureKind::InvalidOutput, context.path,
            "Probe backend returned no output", "the JSON payload is empty"));
    }

    JsonParseLimits limits;
    limits.maxDepth = context.maxJsonDepth;
    limits.maxStringLength = 64u * 1024u;
    limits.maxContainerElements =
        std::max<std::size_t>(4096u, context.maxStreams * 8u);
    limits.maxInputBytes = 16u * 1024u * 1024u;

    const auto parsed = parseJson(json, limits);

    if (!parsed)
    {
        return Result<ProbedMedia, ProbeFailure>::failure(makeProbeFailure(
            ProbeFailureKind::MalformedJson, context.path,
            "Probe backend returned malformed JSON",
            parsed.error().message + " at byte " +
                std::to_string(parsed.error().byteOffset)));
    }

    const JsonValue &root = parsed.value();

    if (!root.isObject())
    {
        return Result<ProbedMedia, ProbeFailure>::failure(makeProbeFailure(
            ProbeFailureKind::InvalidOutput, context.path,
            "Probe backend returned an unexpected JSON value",
            "the root value must be an object"));
    }

    if (const JsonValue *error = root.find("error");
        error != nullptr && error->isObject())
    {
        std::string message;

        if (const std::optional<std::string> text =
                scalarMember(*error, "string");
            text.has_value())
        {
            message = *text;
        }
        else if (const std::optional<std::string> fallbackText =
                     scalarMember(*error, "message");
                 fallbackText.has_value())
        {
            message = *fallbackText;
        }

        if (message.empty())
        {
            message = "the backend reported an unspecified media error";
        }

        const ProbeFailureKind kind = classifyErrorObject(message);

        return Result<ProbedMedia, ProbeFailure>::failure(makeProbeFailure(
            kind, context.path, "The media could not be inspected",
            detail::sanitizeDiagnostic(message)));
    }

    const JsonValue *streamsValue = root.find("streams");

    if (streamsValue == nullptr || !streamsValue->isArray())
    {
        return Result<ProbedMedia, ProbeFailure>::failure(makeProbeFailure(
            ProbeFailureKind::MissingMetadata, context.path,
            "Probe output is missing stream metadata",
            "the 'streams' array is absent or not an array"));
    }

    const std::vector<JsonValue> &streamObjects = streamsValue->elements();

    if (streamObjects.empty())
    {
        return Result<ProbedMedia, ProbeFailure>::failure(makeProbeFailure(
            ProbeFailureKind::NoStreams, context.path,
            "The media contains no streams",
            "the backend reported an empty 'streams' array"));
    }

    if (streamObjects.size() > context.maxStreams)
    {
        return Result<ProbedMedia, ProbeFailure>::failure(makeProbeFailure(
            ProbeFailureKind::ResourceExhausted, context.path,
            "Probe output exceeds the stream limit",
            std::to_string(streamObjects.size()) + " streams were reported; " +
                std::to_string(context.maxStreams) + " are allowed"));
    }

    std::vector<ProbeWarning> warnings;
    std::vector<MediaStream> streams;
    std::vector<StreamExtras> extras;
    streams.reserve(streamObjects.size());
    extras.reserve(streamObjects.size());

    std::vector<std::uint32_t> seenIndexes;
    seenIndexes.reserve(streamObjects.size());

    for (const JsonValue &streamObject : streamObjects)
    {
        if (!streamObject.isObject())
        {
            addWarning(warnings, ProbeWarningCode::InvalidField,
                       "a stream entry is not a JSON object and was ignored");
            continue;
        }

        const std::optional<std::uint64_t> indexValue =
            uintMember(streamObject, "index");

        if (!indexValue.has_value() ||
            *indexValue > std::numeric_limits<std::uint32_t>::max())
        {
            addWarning(warnings, ProbeWarningCode::MissingStreamIndex,
                       "a stream without a valid source-local index was "
                       "ignored");
            continue;
        }

        const auto index = static_cast<std::uint32_t>(*indexValue);

        if (std::find(seenIndexes.begin(), seenIndexes.end(), index) !=
            seenIndexes.end())
        {
            addWarning(warnings, ProbeWarningCode::DuplicateStreamIndex,
                       "a stream with a duplicate index was ignored", index);
            continue;
        }

        seenIndexes.push_back(index);
        StreamExtras streamExtras;

        auto stream = normalizeStream(streamObject, index, context, warnings,
                                      streamExtras);

        if (!stream)
        {
            return Result<ProbedMedia, ProbeFailure>::failure(stream.error());
        }

        streams.push_back(std::move(stream).value());
        extras.push_back(streamExtras);
    }

    if (streams.empty())
    {
        return Result<ProbedMedia, ProbeFailure>::failure(makeProbeFailure(
            ProbeFailureKind::MissingMetadata, context.path,
            "No usable stream metadata was found",
            "every reported stream was missing required fields"));
    }

    const JsonValue *formatObject = root.find("format");
    std::optional<MediaFormat> format;
    std::optional<std::uint64_t> formatSize;

    if (formatObject != nullptr && formatObject->isObject())
    {
        format = buildFormat(*formatObject, context, warnings);
        formatSize = uintMember(*formatObject, "size");
    }
    else
    {
        addWarning(warnings, ProbeWarningCode::MissingField,
                   "container format metadata is missing");
    }

    std::optional<TimeValue> duration;

    if (formatObject != nullptr && formatObject->isObject())
    {
        if (const std::optional<std::string> durationText =
                scalarMember(*formatObject, "duration");
            durationText.has_value())
        {
            const std::optional<TimeParse> parsedDuration =
                parseSeconds(*durationText);

            if (parsedDuration.has_value() &&
                !parsedDuration->value.isNegative())
            {
                duration = parsedDuration->value;

                if (parsedDuration->inexact)
                {
                    addWarning(warnings, ProbeWarningCode::InexactTime,
                               "container duration was rounded to the nearest "
                               "1/240000 second tick");
                }
            }
        }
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
            addWarning(warnings, ProbeWarningCode::DurationFromStream,
                       "container duration is unavailable; the longest stream "
                       "duration was used");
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

    std::string formatName;

    if (formatObject != nullptr && formatObject->isObject())
    {
        if (const std::optional<std::string> name =
                scalarMember(*formatObject, "format_name");
            name.has_value())
        {
            formatName = *name;
        }
    }

    std::string extension =
        detail::lowerAscii(detail::pathToUtf8(context.path.extension()));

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
        const StreamExtras &videoExtras = extras[firstVideoIndex];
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
        const StreamExtras &videoExtras = extras[firstVideoIndex];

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
                addWarning(warnings, ProbeWarningCode::InvalidField,
                           "image metadata was rejected");
            }
        }
    }

    if (category == MediaCategory::Unknown)
    {
        addWarning(warnings, ProbeWarningCode::MetadataIncomplete,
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

    return Result<ProbedMedia, ProbeFailure>::success(std::move(media));
}

} // namespace keymist::media::probe
