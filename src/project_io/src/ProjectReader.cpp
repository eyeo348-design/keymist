#include "keymist/project_io/ProjectFile.h"

#include "JsonValue.h"
#include "ProjectIoError.h"
#include "ProjectSchema.h"

#include "keymist/core/types/Rational.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/types/Version.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/media/MediaSource.h"
#include "keymist/project/Clip.h"
#include "keymist/project/Marker.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/Sequence.h"
#include "keymist/project/Track.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace keymist::project_io
{

namespace
{

using detail::JsonLimits;
using detail::JsonParseError;
using detail::JsonValue;
using namespace keymist;
using project::kProjectFormatVersion;
using project::ValidationIssue;
using project::ValidationReport;

constexpr std::string_view kFormatName = "keymist-project";

std::string childContext(const std::string &base, std::string_view name)
{
    return base + "." + std::string(name);
}

std::string arrayContext(const std::string &base, std::size_t index)
{
    return base + "[" + std::to_string(index) + "]";
}

std::string issueText(const ValidationReport &report)
{
    if (report.empty())
    {
        return "project validation failed";
    }

    const ValidationIssue &issue = report.issues().front();
    std::string text = std::string(toString(issue.severity));
    text += " ";
    text += std::string(toString(issue.code));
    text += ": ";
    text += issue.message;

    if (!issue.objectId.empty())
    {
        text += " [object ";
        text += issue.objectId;
        text += "]";
    }

    if (!issue.context.empty())
    {
        text += " (";
        text += issue.context;
        text += ")";
    }

    return text;
}

template <typename T>
core::errors::Result<T> invalid(const std::string &context,
                                std::string message)
{
    std::string detail = context;
    detail += ": ";
    detail += std::move(message);

    return core::errors::Result<T>::failure(detail::ioError(
        core::errors::ErrorCode::ProjectFileInvalid, "Invalid project file",
        std::move(detail)));
}

template <typename T>
core::errors::Result<T> unsupportedVersion(std::string_view found)
{
    std::string detail = "file format version '";
    detail += found;
    detail += "'; supported major/minor is ";
    detail += kProjectFormatVersion.toString();

    return core::errors::Result<T>::failure(detail::ioError(
        core::errors::ErrorCode::ProjectFileUnsupportedVersion,
        "Unsupported project file version", std::move(detail)));
}

template <typename T>
core::errors::Result<T> domainFailure(const core::errors::Error &error)
{
    return core::errors::Result<T>::failure(detail::ioError(
        core::errors::ErrorCode::ProjectFileInvalid, "Invalid project file",
        error.format()));
}

core::errors::Result<void>
requireObject(const JsonValue &value, const std::string &context)
{
    if (!value.isObject())
    {
        return invalid<void>(context, "expected a JSON object");
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void>
checkUnknown(const JsonValue &value,
             std::initializer_list<std::string_view> allowed,
             const std::string &context)
{
    for (const auto &member : value.members())
    {
        bool known = false;

        for (const std::string_view key : allowed)
        {
            if (member.first == key)
            {
                known = true;
                break;
            }
        }

        if (!known)
        {
            return invalid<void>(context,
                                 "unknown field '" + member.first + "'");
        }
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<const JsonValue *>
requireMember(const JsonValue &object, std::string_view key,
              const std::string &context)
{
    const JsonValue *member = object.find(key);

    if (member == nullptr)
    {
        return invalid<const JsonValue *>(context,
                                          "missing field '" + std::string(key) +
                                              "'");
    }

    return core::errors::Result<const JsonValue *>::success(member);
}

core::errors::Result<std::string>
readString(const JsonValue &value, const std::string &context)
{
    if (!value.isString())
    {
        return invalid<std::string>(context, "expected a JSON string");
    }

    return core::errors::Result<std::string>::success(value.text());
}

core::errors::Result<bool>
readBool(const JsonValue &value, const std::string &context)
{
    if (!value.isBool())
    {
        return invalid<bool>(context, "expected true or false");
    }

    return core::errors::Result<bool>::success(value.boolValue());
}

template <typename T>
core::errors::Result<T> readInteger(const JsonValue &value,
                                    const std::string &context)
{
    if (!value.isNumber())
    {
        return invalid<T>(context, "expected an integer");
    }

    const std::string &token = value.text();
    T result{};
    const auto parsed =
        std::from_chars(token.data(), token.data() + token.size(), result);

    if (parsed.ec != std::errc{} ||
        parsed.ptr != token.data() + token.size())
    {
        return invalid<T>(context, "expected an exact integer");
    }

    if constexpr (std::is_unsigned_v<T>)
    {
        if (!token.empty() && token.front() == '-')
        {
            return invalid<T>(context, "expected a non-negative integer");
        }
    }

    return core::errors::Result<T>::success(result);
}

core::errors::Result<std::uint16_t>
readUInt16(const JsonValue &value, const std::string &context)
{
    const auto parsed = readInteger<unsigned int>(value, context);

    if (!parsed)
    {
        return core::errors::Result<std::uint16_t>::failure(parsed.error());
    }

    if (parsed.value() >
        static_cast<unsigned int>(std::numeric_limits<std::uint16_t>::max()))
    {
        return invalid<std::uint16_t>(context, "integer is out of range");
    }

    return core::errors::Result<std::uint16_t>::success(
        static_cast<std::uint16_t>(parsed.value()));
}

core::errors::Result<std::uint32_t>
readUInt32(const JsonValue &value, const std::string &context)
{
    const auto parsed = readInteger<std::uint64_t>(value, context);

    if (!parsed)
    {
        return core::errors::Result<std::uint32_t>::failure(parsed.error());
    }

    if (parsed.value() >
        static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max()))
    {
        return invalid<std::uint32_t>(context, "integer is out of range");
    }

    return core::errors::Result<std::uint32_t>::success(
        static_cast<std::uint32_t>(parsed.value()));
}

core::errors::Result<std::int32_t>
readInt32(const JsonValue &value, const std::string &context)
{
    const auto parsed = readInteger<std::int64_t>(value, context);

    if (!parsed)
    {
        return core::errors::Result<std::int32_t>::failure(parsed.error());
    }

    if (parsed.value() < std::numeric_limits<std::int32_t>::min() ||
        parsed.value() > std::numeric_limits<std::int32_t>::max())
    {
        return invalid<std::int32_t>(context, "integer is out of range");
    }

    return core::errors::Result<std::int32_t>::success(
        static_cast<std::int32_t>(parsed.value()));
}

core::errors::Result<std::string>
readStringMember(const JsonValue &object, std::string_view key,
                 const std::string &context)
{
    const auto member = requireMember(object, key, context);

    if (!member)
    {
        return core::errors::Result<std::string>::failure(member.error());
    }

    return readString(*member.value(), childContext(context, key));
}

core::errors::Result<std::optional<std::string>>
readOptionalStringMember(const JsonValue &object, std::string_view key,
                         const std::string &context)
{
    const JsonValue *member = object.find(key);

    if (member == nullptr)
    {
        return core::errors::Result<std::optional<std::string>>::success(
            std::nullopt);
    }

    const auto value = readString(*member, childContext(context, key));

    if (!value)
    {
        return core::errors::Result<std::optional<std::string>>::failure(
            value.error());
    }

    return core::errors::Result<std::optional<std::string>>::success(
        value.value());
}

core::errors::Result<std::int64_t>
readInt64Member(const JsonValue &object, std::string_view key,
                const std::string &context)
{
    const auto member = requireMember(object, key, context);

    if (!member)
    {
        return core::errors::Result<std::int64_t>::failure(member.error());
    }

    return readInteger<std::int64_t>(*member.value(),
                                     childContext(context, key));
}

core::errors::Result<std::optional<std::int64_t>>
readOptionalInt64Member(const JsonValue &object, std::string_view key,
                        const std::string &context)
{
    const JsonValue *member = object.find(key);

    if (member == nullptr)
    {
        return core::errors::Result<std::optional<std::int64_t>>::success(
            std::nullopt);
    }

    const auto value =
        readInteger<std::int64_t>(*member, childContext(context, key));

    if (!value)
    {
        return core::errors::Result<std::optional<std::int64_t>>::failure(
            value.error());
    }

    return core::errors::Result<std::optional<std::int64_t>>::success(
        value.value());
}

core::errors::Result<std::uint64_t>
readUInt64Member(const JsonValue &object, std::string_view key,
                 const std::string &context)
{
    const auto member = requireMember(object, key, context);

    if (!member)
    {
        return core::errors::Result<std::uint64_t>::failure(member.error());
    }

    return readInteger<std::uint64_t>(*member.value(),
                                      childContext(context, key));
}

core::errors::Result<std::optional<std::uint64_t>>
readOptionalUInt64Member(const JsonValue &object, std::string_view key,
                         const std::string &context)
{
    const JsonValue *member = object.find(key);

    if (member == nullptr)
    {
        return core::errors::Result<std::optional<std::uint64_t>>::success(
            std::nullopt);
    }

    const auto value =
        readInteger<std::uint64_t>(*member, childContext(context, key));

    if (!value)
    {
        return core::errors::Result<std::optional<std::uint64_t>>::failure(
            value.error());
    }

    return core::errors::Result<std::optional<std::uint64_t>>::success(
        value.value());
}

core::errors::Result<std::optional<std::uint16_t>>
readOptionalUInt16Member(const JsonValue &object, std::string_view key,
                         const std::string &context)
{
    const JsonValue *member = object.find(key);

    if (member == nullptr)
    {
        return core::errors::Result<std::optional<std::uint16_t>>::success(
            std::nullopt);
    }

    const auto value = readUInt16(*member, childContext(context, key));

    if (!value)
    {
        return core::errors::Result<std::optional<std::uint16_t>>::failure(
            value.error());
    }

    return core::errors::Result<std::optional<std::uint16_t>>::success(
        value.value());
}

core::errors::Result<std::optional<std::uint32_t>>
readOptionalUInt32Member(const JsonValue &object, std::string_view key,
                         const std::string &context)
{
    const JsonValue *member = object.find(key);

    if (member == nullptr)
    {
        return core::errors::Result<std::optional<std::uint32_t>>::success(
            std::nullopt);
    }

    const auto value = readUInt32(*member, childContext(context, key));

    if (!value)
    {
        return core::errors::Result<std::optional<std::uint32_t>>::failure(
            value.error());
    }

    return core::errors::Result<std::optional<std::uint32_t>>::success(
        value.value());
}

core::errors::Result<bool>
readBoolMember(const JsonValue &object, std::string_view key,
               const std::string &context)
{
    const auto member = requireMember(object, key, context);

    if (!member)
    {
        return core::errors::Result<bool>::failure(member.error());
    }

    return readBool(*member.value(), childContext(context, key));
}

core::errors::Result<bool>
readOptionalBoolMember(const JsonValue &object, std::string_view key,
                       bool fallback, const std::string &context)
{
    const JsonValue *member = object.find(key);

    if (member == nullptr)
    {
        return core::errors::Result<bool>::success(fallback);
    }

    return readBool(*member, childContext(context, key));
}

core::errors::Result<core::types::Version>
readVersion(const JsonValue &value, const std::string &context)
{
    const auto text = readString(value, context);

    if (!text)
    {
        return core::errors::Result<core::types::Version>::failure(
            text.error());
    }

    const auto version = core::types::Version::parse(text.value());

    if (!version)
    {
        return invalid<core::types::Version>(context,
                                             "invalid version string");
    }

    return core::errors::Result<core::types::Version>::success(
        version.value());
}

core::errors::Result<core::types::Rational>
readRationalValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<core::types::Rational>::failure(
            object.error());
    }

    const auto unknown =
        checkUnknown(value, {"numerator", "denominator"}, context);

    if (!unknown)
    {
        return core::errors::Result<core::types::Rational>::failure(
            unknown.error());
    }

    const auto numeratorMember = requireMember(value, "numerator", context);

    if (!numeratorMember)
    {
        return core::errors::Result<core::types::Rational>::failure(
            numeratorMember.error());
    }

    const auto denominatorMember =
        requireMember(value, "denominator", context);

    if (!denominatorMember)
    {
        return core::errors::Result<core::types::Rational>::failure(
            denominatorMember.error());
    }

    const auto numerator = readInt32(*numeratorMember.value(),
                                     childContext(context, "numerator"));

    if (!numerator)
    {
        return core::errors::Result<core::types::Rational>::failure(
            numerator.error());
    }

    const auto denominator = readInt32(*denominatorMember.value(),
                                       childContext(context, "denominator"));

    if (!denominator)
    {
        return core::errors::Result<core::types::Rational>::failure(
            denominator.error());
    }

    const auto rational = core::types::Rational::fromFraction(
        numerator.value(), denominator.value());

    if (!rational)
    {
        return domainFailure<core::types::Rational>(rational.error());
    }

    return core::errors::Result<core::types::Rational>::success(
        rational.value());
}

core::errors::Result<core::time::FrameRate>
readFrameRateValue(const JsonValue &value, const std::string &context)
{
    const auto rational = readRationalValue(value, context);

    if (!rational)
    {
        return core::errors::Result<core::time::FrameRate>::failure(
            rational.error());
    }

    const auto rate = core::time::FrameRate::fromFraction(
        rational.value().numerator(), rational.value().denominator());

    if (!rate)
    {
        return domainFailure<core::time::FrameRate>(rate.error());
    }

    return core::errors::Result<core::time::FrameRate>::success(rate.value());
}

core::errors::Result<core::time::Timebase>
readTimebaseValue(const JsonValue &value, const std::string &context)
{
    const auto rational = readRationalValue(value, context);

    if (!rational)
    {
        return core::errors::Result<core::time::Timebase>::failure(
            rational.error());
    }

    const auto timebase =
        core::time::Timebase::fromSecondsPerTick(rational.value());

    if (!timebase)
    {
        return domainFailure<core::time::Timebase>(timebase.error());
    }

    return core::errors::Result<core::time::Timebase>::success(
        timebase.value());
}

core::errors::Result<core::video::VideoResolution>
readResolutionValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<core::video::VideoResolution>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(value, {"width", "height"}, context);

    if (!unknown)
    {
        return core::errors::Result<core::video::VideoResolution>::failure(
            unknown.error());
    }

    const auto widthMember = requireMember(value, "width", context);

    if (!widthMember)
    {
        return core::errors::Result<core::video::VideoResolution>::failure(
            widthMember.error());
    }

    const auto heightMember = requireMember(value, "height", context);

    if (!heightMember)
    {
        return core::errors::Result<core::video::VideoResolution>::failure(
            heightMember.error());
    }

    const auto width =
        readInt32(*widthMember.value(), childContext(context, "width"));

    if (!width)
    {
        return core::errors::Result<core::video::VideoResolution>::failure(
            width.error());
    }

    const auto height =
        readInt32(*heightMember.value(), childContext(context, "height"));

    if (!height)
    {
        return core::errors::Result<core::video::VideoResolution>::failure(
            height.error());
    }

    const auto resolution =
        core::video::VideoResolution::fromDimensions(width.value(),
                                                     height.value());

    if (!resolution)
    {
        return domainFailure<core::video::VideoResolution>(
            resolution.error());
    }

    return core::errors::Result<core::video::VideoResolution>::success(
        resolution.value());
}

core::errors::Result<core::video::VideoScan>
readScanValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<core::video::VideoScan>::failure(
            object.error());
    }

    const auto unknown =
        checkUnknown(value, {"mode", "fieldOrder"}, context);

    if (!unknown)
    {
        return core::errors::Result<core::video::VideoScan>::failure(
            unknown.error());
    }

    const auto modeValue = readStringMember(value, "mode", context);

    if (!modeValue)
    {
        return core::errors::Result<core::video::VideoScan>::failure(
            modeValue.error());
    }

    const auto fieldOrderValue =
        readStringMember(value, "fieldOrder", context);

    if (!fieldOrderValue)
    {
        return core::errors::Result<core::video::VideoScan>::failure(
            fieldOrderValue.error());
    }

    const auto mode = detail::parseScanMode(modeValue.value());

    if (!mode)
    {
        return core::errors::Result<core::video::VideoScan>::failure(
            mode.error());
    }

    const auto fieldOrder = detail::parseFieldOrder(fieldOrderValue.value());

    if (!fieldOrder)
    {
        return core::errors::Result<core::video::VideoScan>::failure(
            fieldOrder.error());
    }

    const auto scan = core::video::VideoScan::create(mode.value(),
                                                     fieldOrder.value());

    if (!scan)
    {
        return domainFailure<core::video::VideoScan>(scan.error());
    }

    return core::errors::Result<core::video::VideoScan>::success(scan.value());
}

core::errors::Result<core::video::VideoFormat>
readVideoFormatValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"resolution", "frameRate", "scan", "pixelAspectRatio",
         "colorimetry"},
        context);

    if (!unknown)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            unknown.error());
    }

    const auto resolutionMember =
        requireMember(value, "resolution", context);

    if (!resolutionMember)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            resolutionMember.error());
    }

    const auto frameRateMember = requireMember(value, "frameRate", context);

    if (!frameRateMember)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            frameRateMember.error());
    }

    const auto scanMember = requireMember(value, "scan", context);

    if (!scanMember)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            scanMember.error());
    }

    const auto pixelAspectMember =
        requireMember(value, "pixelAspectRatio", context);

    if (!pixelAspectMember)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            pixelAspectMember.error());
    }

    const auto colorimetryMember =
        requireMember(value, "colorimetry", context);

    if (!colorimetryMember)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            colorimetryMember.error());
    }

    const auto resolution = readResolutionValue(
        *resolutionMember.value(), childContext(context, "resolution"));

    if (!resolution)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            resolution.error());
    }

    const auto frameRate = readFrameRateValue(
        *frameRateMember.value(), childContext(context, "frameRate"));

    if (!frameRate)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            frameRate.error());
    }

    const auto scan = readScanValue(*scanMember.value(),
                                    childContext(context, "scan"));

    if (!scan)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            scan.error());
    }

    const auto pixelAspect = readRationalValue(
        *pixelAspectMember.value(),
        childContext(context, "pixelAspectRatio"));

    if (!pixelAspect)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            pixelAspect.error());
    }

    const auto pixelAspectValue = core::video::PixelAspectRatio::fromFraction(
        pixelAspect.value().numerator(), pixelAspect.value().denominator());

    if (!pixelAspectValue)
    {
        return domainFailure<core::video::VideoFormat>(
            pixelAspectValue.error());
    }

    const auto colorimetryText = readString(
        *colorimetryMember.value(), childContext(context, "colorimetry"));

    if (!colorimetryText)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            colorimetryText.error());
    }

    const auto colorimetry =
        detail::parseColorimetry(colorimetryText.value());

    if (!colorimetry)
    {
        return core::errors::Result<core::video::VideoFormat>::failure(
            colorimetry.error());
    }

    const auto format = core::video::VideoFormat::create(
        resolution.value(), frameRate.value(), scan.value(),
        pixelAspectValue.value(), colorimetry.value());

    if (!format)
    {
        return domainFailure<core::video::VideoFormat>(format.error());
    }

    return core::errors::Result<core::video::VideoFormat>::success(
        format.value());
}

core::errors::Result<core::video::SequenceConfig>
readSequenceConfigValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<core::video::SequenceConfig>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(value, {"format"}, context);

    if (!unknown)
    {
        return core::errors::Result<core::video::SequenceConfig>::failure(
            unknown.error());
    }

    const auto formatMember = requireMember(value, "format", context);

    if (!formatMember)
    {
        return core::errors::Result<core::video::SequenceConfig>::failure(
            formatMember.error());
    }

    const auto format = readVideoFormatValue(
        *formatMember.value(), childContext(context, "format"));

    if (!format)
    {
        return core::errors::Result<core::video::SequenceConfig>::failure(
            format.error());
    }

    const auto config =
        core::video::SequenceConfig::create(format.value());

    if (!config)
    {
        return domainFailure<core::video::SequenceConfig>(config.error());
    }

    return core::errors::Result<core::video::SequenceConfig>::success(
        config.value());
}

core::errors::Result<project::WallClockTime>
readWallClockValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::WallClockTime>::failure(
            object.error());
    }

    const auto unknown =
        checkUnknown(value, {"seconds", "nanoseconds"}, context);

    if (!unknown)
    {
        return core::errors::Result<project::WallClockTime>::failure(
            unknown.error());
    }

    const auto seconds = readInt64Member(value, "seconds", context);

    if (!seconds)
    {
        return core::errors::Result<project::WallClockTime>::failure(
            seconds.error());
    }

    const auto nanoseconds =
        readInt64Member(value, "nanoseconds", context);

    if (!nanoseconds)
    {
        return core::errors::Result<project::WallClockTime>::failure(
            nanoseconds.error());
    }

    if (nanoseconds.value() < 0 ||
        nanoseconds.value() >= 1000000000LL)
    {
        return invalid<project::WallClockTime>(
            childContext(context, "nanoseconds"),
            "nanoseconds must be in [0, 1000000000)");
    }

    constexpr std::int64_t kMaxSeconds =
        (std::numeric_limits<std::int64_t>::max() - 999999999LL) /
        1000000000LL;

    if (seconds.value() > kMaxSeconds || seconds.value() < -kMaxSeconds)
    {
        return invalid<project::WallClockTime>(
            childContext(context, "seconds"),
            "wall-clock time is out of the representable range");
    }

    using namespace std::chrono;

    const auto sinceEpoch =
        std::chrono::seconds(seconds.value()) +
        std::chrono::nanoseconds(nanoseconds.value());

    return core::errors::Result<project::WallClockTime>::success(
        project::WallClockTime(
            duration_cast<system_clock::duration>(sinceEpoch)));
}

core::errors::Result<std::filesystem::path>
readPathValue(const JsonValue &value, const std::string &context)
{
    const auto text = readString(value, context);

    if (!text)
    {
        return core::errors::Result<std::filesystem::path>::failure(
            text.error());
    }

    try
    {
        const std::u8string utf8(
            reinterpret_cast<const char8_t *>(text.value().data()),
            text.value().size());

        return core::errors::Result<std::filesystem::path>::success(
            std::filesystem::path(utf8));
    }
    catch (const std::exception &)
    {
        return invalid<std::filesystem::path>(
            context, "path cannot be constructed from UTF-8 text");
    }
}

core::errors::Result<project::Marker>
readMarkerValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::Marker>::failure(object.error());
    }

    const auto unknown = checkUnknown(
        value, {"id", "name", "position"}, context);

    if (!unknown)
    {
        return core::errors::Result<project::Marker>::failure(
            unknown.error());
    }

    const auto idText = readStringMember(value, "id", context);

    if (!idText)
    {
        return core::errors::Result<project::Marker>::failure(idText.error());
    }

    const auto parsedMarkerUuid = core::uuid::Uuid::parse(idText.value());

    if (!parsedMarkerUuid)
    {
        return invalid<project::Marker>(childContext(context, "id"),
                                        "invalid marker identity");
    }

    const auto id =
        core::types::MarkerId::fromUuid(parsedMarkerUuid.value());

    if (!id)
    {
        return invalid<project::Marker>(childContext(context, "id"),
                                        "marker identity must not be Nil");
    }

    const auto name = readStringMember(value, "name", context);

    if (!name)
    {
        return core::errors::Result<project::Marker>::failure(name.error());
    }

    const auto position = readInt64Member(value, "position", context);

    if (!position)
    {
        return core::errors::Result<project::Marker>::failure(
            position.error());
    }

    const auto marker = project::Marker::create(
        id.value(), name.value(),
        core::types::TimeValue::fromTicks(position.value()));

    if (!marker)
    {
        return domainFailure<project::Marker>(marker.error());
    }

    return core::errors::Result<project::Marker>::success(marker.value());
}

core::errors::Result<std::vector<project::Marker>>
readMarkersValue(const JsonValue &value, const std::string &context)
{
    if (!value.isArray())
    {
        return invalid<std::vector<project::Marker>>(
            context, "expected a JSON array");
    }

    std::vector<project::Marker> markers;

    for (std::size_t index = 0; index < value.elements().size(); ++index)
    {
        const auto marker =
            readMarkerValue(value.elements()[index],
                            arrayContext(context, index));

        if (!marker)
        {
            return core::errors::Result<std::vector<project::Marker>>::failure(
                marker.error());
        }

        markers.push_back(marker.value());
    }

    return core::errors::Result<std::vector<project::Marker>>::success(
        std::move(markers));
}

core::errors::Result<project::Clip>
readClipValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::Clip>::failure(object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"id", "mediaId", "type", "timelineStart", "sourceRange", "linkGroup",
         "name", "enabled", "markers"},
        context);

    if (!unknown)
    {
        return core::errors::Result<project::Clip>::failure(unknown.error());
    }

    const auto idText = readStringMember(value, "id", context);

    if (!idText)
    {
        return core::errors::Result<project::Clip>::failure(idText.error());
    }

    const auto parsedUuid = core::uuid::Uuid::parse(idText.value());

    if (!parsedUuid)
    {
        return invalid<project::Clip>(childContext(context, "id"),
                                      "invalid clip identity");
    }

    const auto id = core::types::ClipId::fromUuid(parsedUuid.value());

    if (!id)
    {
        return invalid<project::Clip>(childContext(context, "id"),
                                      "clip identity must not be Nil");
    }

    const auto mediaIdText = readStringMember(value, "mediaId", context);

    if (!mediaIdText)
    {
        return core::errors::Result<project::Clip>::failure(
            mediaIdText.error());
    }

    const auto parsedMediaUuid = core::uuid::Uuid::parse(mediaIdText.value());

    if (!parsedMediaUuid)
    {
        return invalid<project::Clip>(childContext(context, "mediaId"),
                                      "invalid media identity");
    }

    const auto mediaId =
        core::types::MediaId::fromUuid(parsedMediaUuid.value());

    if (!mediaId)
    {
        return invalid<project::Clip>(childContext(context, "mediaId"),
                                      "media identity must not be Nil");
    }

    const auto typeText = readStringMember(value, "type", context);

    if (!typeText)
    {
        return core::errors::Result<project::Clip>::failure(typeText.error());
    }

    const auto type = detail::parseClipType(typeText.value());

    if (!type)
    {
        return core::errors::Result<project::Clip>::failure(type.error());
    }

    const auto timelineStart =
        readInt64Member(value, "timelineStart", context);

    if (!timelineStart)
    {
        return core::errors::Result<project::Clip>::failure(
            timelineStart.error());
    }

    const auto rangeMember = requireMember(value, "sourceRange", context);

    if (!rangeMember)
    {
        return core::errors::Result<project::Clip>::failure(
            rangeMember.error());
    }

    const auto rangeObject =
        requireObject(*rangeMember.value(),
                      childContext(context, "sourceRange"));

    if (!rangeObject)
    {
        return core::errors::Result<project::Clip>::failure(
            rangeObject.error());
    }

    const auto unknownRange = checkUnknown(
        *rangeMember.value(), {"start", "end"},
        childContext(context, "sourceRange"));

    if (!unknownRange)
    {
        return core::errors::Result<project::Clip>::failure(
            unknownRange.error());
    }

    const auto rangeStart = readInt64Member(
        *rangeMember.value(), "start", childContext(context, "sourceRange"));

    if (!rangeStart)
    {
        return core::errors::Result<project::Clip>::failure(
            rangeStart.error());
    }

    const auto rangeEnd = readInt64Member(
        *rangeMember.value(), "end", childContext(context, "sourceRange"));

    if (!rangeEnd)
    {
        return core::errors::Result<project::Clip>::failure(rangeEnd.error());
    }

    const auto sourceRange = core::types::TimeRange::fromBounds(
        core::types::TimeValue::fromTicks(rangeStart.value()),
        core::types::TimeValue::fromTicks(rangeEnd.value()));

    if (!sourceRange)
    {
        return domainFailure<project::Clip>(sourceRange.error());
    }

    std::optional<core::types::LinkGroupId> linkGroup;

    if (const JsonValue *linkValue = value.find("linkGroup"))
    {
        const auto linkText =
            readString(*linkValue, childContext(context, "linkGroup"));

        if (!linkText)
        {
            return core::errors::Result<project::Clip>::failure(
                linkText.error());
        }

        const auto parsedLink =
            core::uuid::Uuid::parse(linkText.value());

        if (!parsedLink)
        {
            return invalid<project::Clip>(
                childContext(context, "linkGroup"),
                "invalid link group identity");
        }

        const auto link =
            core::types::LinkGroupId::fromUuid(parsedLink.value());

        if (!link)
        {
            return invalid<project::Clip>(
                childContext(context, "linkGroup"),
                "link group identity must not be Nil");
        }

        linkGroup = link.value();
    }

    const auto name = readStringMember(value, "name", context);

    if (!name)
    {
        return core::errors::Result<project::Clip>::failure(name.error());
    }

    const auto enabled =
        readOptionalBoolMember(value, "enabled", true, context);

    if (!enabled)
    {
        return core::errors::Result<project::Clip>::failure(enabled.error());
    }

    const auto clip = project::Clip::create(
        id.value(), mediaId.value(), type.value(),
        core::types::TimeValue::fromTicks(timelineStart.value()),
        sourceRange.value(), name.value(), linkGroup);

    if (!clip)
    {
        return domainFailure<project::Clip>(clip.error());
    }

    project::Clip result = clip.value();

    if (!enabled.value())
    {
        result = result.withEnabled(false);
    }

    const auto markersMember = requireMember(value, "markers", context);

    if (!markersMember)
    {
        return core::errors::Result<project::Clip>::failure(
            markersMember.error());
    }

    const auto markers = readMarkersValue(
        *markersMember.value(), childContext(context, "markers"));

    if (!markers)
    {
        return core::errors::Result<project::Clip>::failure(markers.error());
    }

    for (const project::Marker &marker : markers.value())
    {
        const auto updated = result.withAddedMarker(marker);

        if (!updated)
        {
            return domainFailure<project::Clip>(updated.error());
        }

        result = updated.value();
    }

    return core::errors::Result<project::Clip>::success(std::move(result));
}

core::errors::Result<project::Track>
readTrackValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::Track>::failure(object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"id", "name", "type", "order", "enabled", "locked", "muted",
         "clips"},
        context);

    if (!unknown)
    {
        return core::errors::Result<project::Track>::failure(unknown.error());
    }

    const auto idText = readStringMember(value, "id", context);

    if (!idText)
    {
        return core::errors::Result<project::Track>::failure(idText.error());
    }

    const auto parsedUuid = core::uuid::Uuid::parse(idText.value());

    if (!parsedUuid)
    {
        return invalid<project::Track>(childContext(context, "id"),
                                       "invalid track identity");
    }

    const auto id = core::types::TrackId::fromUuid(parsedUuid.value());

    if (!id)
    {
        return invalid<project::Track>(childContext(context, "id"),
                                       "track identity must not be Nil");
    }

    const auto name = readStringMember(value, "name", context);

    if (!name)
    {
        return core::errors::Result<project::Track>::failure(name.error());
    }

    const auto typeText = readStringMember(value, "type", context);

    if (!typeText)
    {
        return core::errors::Result<project::Track>::failure(typeText.error());
    }

    const auto type = detail::parseTrackType(typeText.value());

    if (!type)
    {
        return core::errors::Result<project::Track>::failure(type.error());
    }

    const auto orderMember = requireMember(value, "order", context);

    if (!orderMember)
    {
        return core::errors::Result<project::Track>::failure(
            orderMember.error());
    }

    const auto order = readUInt32(*orderMember.value(),
                                  childContext(context, "order"));

    if (!order)
    {
        return core::errors::Result<project::Track>::failure(order.error());
    }

    const auto enabled =
        readOptionalBoolMember(value, "enabled", true, context);

    if (!enabled)
    {
        return core::errors::Result<project::Track>::failure(enabled.error());
    }

    const auto locked =
        readOptionalBoolMember(value, "locked", false, context);

    if (!locked)
    {
        return core::errors::Result<project::Track>::failure(locked.error());
    }

    const auto muted =
        readOptionalBoolMember(value, "muted", false, context);

    if (!muted)
    {
        return core::errors::Result<project::Track>::failure(muted.error());
    }

    const auto track =
        project::Track::create(id.value(), name.value(), type.value(),
                               order.value());

    if (!track)
    {
        return domainFailure<project::Track>(track.error());
    }

    project::Track result = track.value();
    result.setEnabled(enabled.value());
    result.setLocked(locked.value());

    const auto mutedResult = result.setMuted(muted.value());

    if (!mutedResult)
    {
        return domainFailure<project::Track>(mutedResult.error());
    }

    const auto clipsMember = requireMember(value, "clips", context);

    if (!clipsMember)
    {
        return core::errors::Result<project::Track>::failure(
            clipsMember.error());
    }

    const auto clips = clipsMember.value();

    if (!clips->isArray())
    {
        return invalid<project::Track>(childContext(context, "clips"),
                                       "expected a JSON array");
    }

    for (std::size_t index = 0; index < clips->elements().size(); ++index)
    {
        const auto clip = readClipValue(
            clips->elements()[index],
            arrayContext(childContext(context, "clips"), index));

        if (!clip)
        {
            return core::errors::Result<project::Track>::failure(
                clip.error());
        }

        const auto added = result.addClip(clip.value());

        if (!added)
        {
            return domainFailure<project::Track>(added.error());
        }
    }

    return core::errors::Result<project::Track>::success(std::move(result));
}

core::errors::Result<project::Sequence>
readSequenceValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::Sequence>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value, {"id", "name", "config", "explicitEnd", "tracks", "markers"},
        context);

    if (!unknown)
    {
        return core::errors::Result<project::Sequence>::failure(
            unknown.error());
    }

    const auto idText = readStringMember(value, "id", context);

    if (!idText)
    {
        return core::errors::Result<project::Sequence>::failure(
            idText.error());
    }

    const auto parsedUuid = core::uuid::Uuid::parse(idText.value());

    if (!parsedUuid)
    {
        return invalid<project::Sequence>(childContext(context, "id"),
                                          "invalid sequence identity");
    }

    const auto id = core::types::SequenceId::fromUuid(parsedUuid.value());

    if (!id)
    {
        return invalid<project::Sequence>(childContext(context, "id"),
                                          "sequence identity must not be Nil");
    }

    const auto name = readStringMember(value, "name", context);

    if (!name)
    {
        return core::errors::Result<project::Sequence>::failure(name.error());
    }

    const auto configMember = requireMember(value, "config", context);

    if (!configMember)
    {
        return core::errors::Result<project::Sequence>::failure(
            configMember.error());
    }

    const auto config = readSequenceConfigValue(
        *configMember.value(), childContext(context, "config"));

    if (!config)
    {
        return core::errors::Result<project::Sequence>::failure(
            config.error());
    }

    const auto sequence = project::Sequence::create(
        id.value(), name.value(), config.value());

    if (!sequence)
    {
        return domainFailure<project::Sequence>(sequence.error());
    }

    project::Sequence result = sequence.value();

    if (const JsonValue *endValue = value.find("explicitEnd"))
    {
        const auto end = readInteger<std::int64_t>(
            *endValue, childContext(context, "explicitEnd"));

        if (!end)
        {
            return core::errors::Result<project::Sequence>::failure(
                end.error());
        }

        const auto setEnd = result.setExplicitEnd(
            core::types::TimeValue::fromTicks(end.value()));

        if (!setEnd)
        {
            return domainFailure<project::Sequence>(setEnd.error());
        }
    }

    const auto tracksMember = requireMember(value, "tracks", context);

    if (!tracksMember)
    {
        return core::errors::Result<project::Sequence>::failure(
            tracksMember.error());
    }

    if (!tracksMember.value()->isArray())
    {
        return invalid<project::Sequence>(childContext(context, "tracks"),
                                          "expected a JSON array");
    }

    for (std::size_t index = 0;
         index < tracksMember.value()->elements().size(); ++index)
    {
        const auto track = readTrackValue(
            tracksMember.value()->elements()[index],
            arrayContext(childContext(context, "tracks"), index));

        if (!track)
        {
            return core::errors::Result<project::Sequence>::failure(
                track.error());
        }

        const auto added = result.addTrack(track.value());

        if (!added)
        {
            return domainFailure<project::Sequence>(added.error());
        }
    }

    const auto markersMember = requireMember(value, "markers", context);

    if (!markersMember)
    {
        return core::errors::Result<project::Sequence>::failure(
            markersMember.error());
    }

    const auto markers = readMarkersValue(
        *markersMember.value(), childContext(context, "markers"));

    if (!markers)
    {
        return core::errors::Result<project::Sequence>::failure(
            markers.error());
    }

    for (const project::Marker &marker : markers.value())
    {
        const auto added = result.addMarker(marker);

        if (!added)
        {
            return domainFailure<project::Sequence>(added.error());
        }
    }

    return core::errors::Result<project::Sequence>::success(std::move(result));
}

core::errors::Result<std::vector<project::Sequence>>
readSequencesValue(const JsonValue &value, const std::string &context)
{
    if (!value.isArray())
    {
        return invalid<std::vector<project::Sequence>>(
            context, "expected a JSON array");
    }

    std::vector<project::Sequence> sequences;

    for (std::size_t index = 0; index < value.elements().size(); ++index)
    {
        const auto sequence =
            readSequenceValue(value.elements()[index],
                              arrayContext(context, index));

        if (!sequence)
        {
            return core::errors::Result<
                std::vector<project::Sequence>>::failure(sequence.error());
        }

        sequences.push_back(sequence.value());
    }

    return core::errors::Result<std::vector<project::Sequence>>::success(
        std::move(sequences));
}

core::errors::Result<media::ColorMetadata>
readColorMetadataValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::ColorMetadata>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value, {"colorimetry", "matrix", "range"}, context);

    if (!unknown)
    {
        return core::errors::Result<media::ColorMetadata>::failure(
            unknown.error());
    }

    media::ColorMetadata color;

    if (const JsonValue *member = value.find("colorimetry"))
    {
        const auto text = readString(*member,
                                     childContext(context, "colorimetry"));

        if (!text)
        {
            return core::errors::Result<media::ColorMetadata>::failure(
                text.error());
        }

        const auto parsed = detail::parseColorimetry(text.value());

        if (!parsed)
        {
            return core::errors::Result<media::ColorMetadata>::failure(
                parsed.error());
        }

        color.colorimetry = parsed.value();
    }

    if (const JsonValue *member = value.find("matrix"))
    {
        const auto text =
            readString(*member, childContext(context, "matrix"));

        if (!text)
        {
            return core::errors::Result<media::ColorMetadata>::failure(
                text.error());
        }

        const auto parsed =
            detail::parseMatrixCoefficients(text.value());

        if (!parsed)
        {
            return core::errors::Result<media::ColorMetadata>::failure(
                parsed.error());
        }

        color.matrix = parsed.value();
    }

    if (const JsonValue *member = value.find("range"))
    {
        const auto text = readString(*member, childContext(context, "range"));

        if (!text)
        {
            return core::errors::Result<media::ColorMetadata>::failure(
                text.error());
        }

        const auto parsed = detail::parseColorRange(text.value());

        if (!parsed)
        {
            return core::errors::Result<media::ColorMetadata>::failure(
                parsed.error());
        }

        color.range = parsed.value();
    }

    return core::errors::Result<media::ColorMetadata>::success(color);
}

core::errors::Result<media::MediaFormat>
readMediaFormatValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::MediaFormat>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value, {"identifier", "displayName", "mimeType", "fileExtension"},
        context);

    if (!unknown)
    {
        return core::errors::Result<media::MediaFormat>::failure(
            unknown.error());
    }

    const auto identifier =
        readStringMember(value, "identifier", context);

    if (!identifier)
    {
        return core::errors::Result<media::MediaFormat>::failure(
            identifier.error());
    }

    const auto displayName =
        readStringMember(value, "displayName", context);

    if (!displayName)
    {
        return core::errors::Result<media::MediaFormat>::failure(
            displayName.error());
    }

    const auto mimeType =
        readOptionalStringMember(value, "mimeType", context);

    if (!mimeType)
    {
        return core::errors::Result<media::MediaFormat>::failure(
            mimeType.error());
    }

    const auto extension =
        readOptionalStringMember(value, "fileExtension", context);

    if (!extension)
    {
        return core::errors::Result<media::MediaFormat>::failure(
            extension.error());
    }

    const auto format = media::MediaFormat::create(
        identifier.value(), displayName.value(), mimeType.value(),
        extension.value());

    if (!format)
    {
        return domainFailure<media::MediaFormat>(format.error());
    }

    return core::errors::Result<media::MediaFormat>::success(
        format.value());
}

core::errors::Result<media::CodecInfo>
readCodecValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::CodecInfo>::failure(
            object.error());
    }

    const auto unknown =
        checkUnknown(value, {"identifier", "displayName"}, context);

    if (!unknown)
    {
        return core::errors::Result<media::CodecInfo>::failure(
            unknown.error());
    }

    const auto identifier =
        readStringMember(value, "identifier", context);

    if (!identifier)
    {
        return core::errors::Result<media::CodecInfo>::failure(
            identifier.error());
    }

    const auto displayName =
        readStringMember(value, "displayName", context);

    if (!displayName)
    {
        return core::errors::Result<media::CodecInfo>::failure(
            displayName.error());
    }

    const auto codec =
        media::CodecInfo::create(identifier.value(), displayName.value());

    if (!codec)
    {
        return domainFailure<media::CodecInfo>(codec.error());
    }

    return core::errors::Result<media::CodecInfo>::success(codec.value());
}

core::errors::Result<media::ImageAnimationMetadata>
readAnimationValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::ImageAnimationMetadata>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value, {"status", "frameCount", "duration", "loops"}, context);

    if (!unknown)
    {
        return core::errors::Result<media::ImageAnimationMetadata>::failure(
            unknown.error());
    }

    media::ImageAnimationMetadata animation;

    const auto statusText = readStringMember(value, "status", context);

    if (!statusText)
    {
        return core::errors::Result<media::ImageAnimationMetadata>::failure(
            statusText.error());
    }

    const auto status = detail::parseAnimationStatus(statusText.value());

    if (!status)
    {
        return core::errors::Result<media::ImageAnimationMetadata>::failure(
            status.error());
    }

    animation.status = status.value();

    const auto frameCount =
        readOptionalUInt32Member(value, "frameCount", context);

    if (!frameCount)
    {
        return core::errors::Result<media::ImageAnimationMetadata>::failure(
            frameCount.error());
    }

    animation.frameCount = frameCount.value();

    const auto duration =
        readOptionalInt64Member(value, "duration", context);

    if (!duration)
    {
        return core::errors::Result<media::ImageAnimationMetadata>::failure(
            duration.error());
    }

    if (duration.value().has_value())
    {
        animation.duration =
            core::types::TimeValue::fromTicks(*duration.value());
    }

    if (const JsonValue *loopsValue = value.find("loops"))
    {
        const auto loops =
            readBool(*loopsValue, childContext(context, "loops"));

        if (!loops)
        {
            return core::errors::Result<
                media::ImageAnimationMetadata>::failure(loops.error());
        }

        animation.loops = loops.value();
    }

    return core::errors::Result<media::ImageAnimationMetadata>::success(
        animation);
}

core::errors::Result<media::ImageMetadata>
readImageMetadataValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"resolution", "pixelAspectRatio", "bitDepth", "color", "alpha",
         "orientation", "animation"},
        context);

    if (!unknown)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            unknown.error());
    }

    media::ImageMetadata image;

    if (const JsonValue *member = value.find("resolution"))
    {
        const auto resolution =
            readResolutionValue(*member, childContext(context, "resolution"));

        if (!resolution)
        {
            return core::errors::Result<media::ImageMetadata>::failure(
                resolution.error());
        }

        image.resolution = resolution.value();
    }

    if (const JsonValue *member = value.find("pixelAspectRatio"))
    {
        const auto ratio = readRationalValue(
            *member, childContext(context, "pixelAspectRatio"));

        if (!ratio)
        {
            return core::errors::Result<media::ImageMetadata>::failure(
                ratio.error());
        }

        const auto pixelAspect = core::video::PixelAspectRatio::fromFraction(
            ratio.value().numerator(), ratio.value().denominator());

        if (!pixelAspect)
        {
            return domainFailure<media::ImageMetadata>(
                pixelAspect.error());
        }

        image.pixelAspectRatio = pixelAspect.value();
    }

    const auto bitDepth = readOptionalUInt16Member(value, "bitDepth", context);

    if (!bitDepth)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            bitDepth.error());
    }

    image.bitDepth = bitDepth.value();

    const auto colorMember = requireMember(value, "color", context);

    if (!colorMember)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            colorMember.error());
    }

    const auto color = readColorMetadataValue(
        *colorMember.value(), childContext(context, "color"));

    if (!color)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            color.error());
    }

    image.color = color.value();

    const auto alphaText = readStringMember(value, "alpha", context);

    if (!alphaText)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            alphaText.error());
    }

    const auto alpha = detail::parseImageAlpha(alphaText.value());

    if (!alpha)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            alpha.error());
    }

    image.alpha = alpha.value();

    const auto orientationText =
        readStringMember(value, "orientation", context);

    if (!orientationText)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            orientationText.error());
    }

    const auto orientation =
        detail::parseImageOrientation(orientationText.value());

    if (!orientation)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            orientation.error());
    }

    image.orientation = orientation.value();

    const auto animationMember = requireMember(value, "animation", context);

    if (!animationMember)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            animationMember.error());
    }

    const auto animation = readAnimationValue(
        *animationMember.value(), childContext(context, "animation"));

    if (!animation)
    {
        return core::errors::Result<media::ImageMetadata>::failure(
            animation.error());
    }

    image.animation = animation.value();

    return core::errors::Result<media::ImageMetadata>::success(image);
}

core::errors::Result<media::VideoStreamMetadata>
readVideoMetadataValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"resolution", "nominalFrameRate", "averageFrameRate",
         "frameRateMode", "timebase", "scan", "pixelAspectRatio", "color",
         "bitDepth", "pixelFormat", "bitrateBitsPerSecond", "duration",
         "timestampRange"},
        context);

    if (!unknown)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            unknown.error());
    }

    media::VideoStreamMetadata video;

    if (const JsonValue *member = value.find("resolution"))
    {
        const auto resolution =
            readResolutionValue(*member, childContext(context, "resolution"));

        if (!resolution)
        {
            return core::errors::Result<
                media::VideoStreamMetadata>::failure(resolution.error());
        }

        video.resolution = resolution.value();
    }

    if (const JsonValue *member = value.find("nominalFrameRate"))
    {
        const auto rate = readFrameRateValue(
            *member, childContext(context, "nominalFrameRate"));

        if (!rate)
        {
            return core::errors::Result<
                media::VideoStreamMetadata>::failure(rate.error());
        }

        video.nominalFrameRate = rate.value();
    }

    if (const JsonValue *member = value.find("averageFrameRate"))
    {
        const auto rate = readFrameRateValue(
            *member, childContext(context, "averageFrameRate"));

        if (!rate)
        {
            return core::errors::Result<
                media::VideoStreamMetadata>::failure(rate.error());
        }

        video.averageFrameRate = rate.value();
    }

    const auto modeText =
        readStringMember(value, "frameRateMode", context);

    if (!modeText)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            modeText.error());
    }

    const auto mode = detail::parseFrameRateMode(modeText.value());

    if (!mode)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            mode.error());
    }

    video.frameRateMode = mode.value();

    if (const JsonValue *member = value.find("timebase"))
    {
        const auto timebase =
            readTimebaseValue(*member, childContext(context, "timebase"));

        if (!timebase)
        {
            return core::errors::Result<
                media::VideoStreamMetadata>::failure(timebase.error());
        }

        video.timebase = timebase.value();
    }

    if (const JsonValue *member = value.find("scan"))
    {
        const auto scan =
            readScanValue(*member, childContext(context, "scan"));

        if (!scan)
        {
            return core::errors::Result<media::VideoStreamMetadata>::failure(
                scan.error());
        }

        video.scan = scan.value();
    }

    if (const JsonValue *member = value.find("pixelAspectRatio"))
    {
        const auto ratio = readRationalValue(
            *member, childContext(context, "pixelAspectRatio"));

        if (!ratio)
        {
            return core::errors::Result<
                media::VideoStreamMetadata>::failure(ratio.error());
        }

        const auto pixelAspect = core::video::PixelAspectRatio::fromFraction(
            ratio.value().numerator(), ratio.value().denominator());

        if (!pixelAspect)
        {
            return domainFailure<media::VideoStreamMetadata>(
                pixelAspect.error());
        }

        video.pixelAspectRatio = pixelAspect.value();
    }

    const auto colorMember = requireMember(value, "color", context);

    if (!colorMember)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            colorMember.error());
    }

    const auto color = readColorMetadataValue(
        *colorMember.value(), childContext(context, "color"));

    if (!color)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            color.error());
    }

    video.color = color.value();

    const auto bitDepth =
        readOptionalUInt16Member(value, "bitDepth", context);

    if (!bitDepth)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            bitDepth.error());
    }

    video.bitDepth = bitDepth.value();

    const auto pixelFormat =
        readOptionalStringMember(value, "pixelFormat", context);

    if (!pixelFormat)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            pixelFormat.error());
    }

    video.pixelFormat = pixelFormat.value();

    const auto bitrate =
        readOptionalUInt64Member(value, "bitrateBitsPerSecond", context);

    if (!bitrate)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            bitrate.error());
    }

    video.bitrateBitsPerSecond = bitrate.value();

    const auto duration =
        readOptionalInt64Member(value, "duration", context);

    if (!duration)
    {
        return core::errors::Result<media::VideoStreamMetadata>::failure(
            duration.error());
    }

    if (duration.value().has_value())
    {
        video.duration = core::types::TimeValue::fromTicks(*duration.value());
    }

    if (const JsonValue *rangeValue = value.find("timestampRange"))
    {
        const auto rangeObject =
            requireObject(*rangeValue,
                          childContext(context, "timestampRange"));

        if (!rangeObject)
        {
            return core::errors::Result<
                media::VideoStreamMetadata>::failure(rangeObject.error());
        }

        const auto unknownRange = checkUnknown(
            *rangeValue, {"start", "end"},
            childContext(context, "timestampRange"));

        if (!unknownRange)
        {
            return core::errors::Result<
                media::VideoStreamMetadata>::failure(unknownRange.error());
        }

        const auto start = readInt64Member(
            *rangeValue, "start",
            childContext(context, "timestampRange"));
        const auto end = readInt64Member(
            *rangeValue, "end", childContext(context, "timestampRange"));

        if (!start || !end)
        {
            return core::errors::Result<
                media::VideoStreamMetadata>::failure(start ? end.error()
                                                            : start.error());
        }

        const auto range = core::types::TimeRange::fromBounds(
            core::types::TimeValue::fromTicks(start.value()),
            core::types::TimeValue::fromTicks(end.value()));

        if (!range)
        {
            return domainFailure<media::VideoStreamMetadata>(range.error());
        }

        video.timestampRange = range.value();
    }

    return core::errors::Result<media::VideoStreamMetadata>::success(video);
}

core::errors::Result<media::AudioStreamMetadata>
readAudioMetadataValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"sampleRate", "channelCount", "channelLayout", "bitDepth",
         "sampleFormat", "bitrateBitsPerSecond", "duration", "timebase",
         "sampleCount"},
        context);

    if (!unknown)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            unknown.error());
    }

    media::AudioStreamMetadata audio;

    if (const JsonValue *member = value.find("sampleRate"))
    {
        const auto rate =
            readInt32(*member, childContext(context, "sampleRate"));

        if (!rate)
        {
            return core::errors::Result<
                media::AudioStreamMetadata>::failure(rate.error());
        }

        const auto sampleRate =
            core::time::SampleRate::fromHertz(rate.value());

        if (!sampleRate)
        {
            return domainFailure<media::AudioStreamMetadata>(
                sampleRate.error());
        }

        audio.sampleRate = sampleRate.value();
    }

    const auto channelCount =
        readOptionalUInt16Member(value, "channelCount", context);

    if (!channelCount)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            channelCount.error());
    }

    audio.channelCount = channelCount.value();

    const auto layoutText =
        readStringMember(value, "channelLayout", context);

    if (!layoutText)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            layoutText.error());
    }

    const auto layout = detail::parseChannelLayout(layoutText.value());

    if (!layout)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            layout.error());
    }

    audio.channelLayout = layout.value();

    const auto bitDepth =
        readOptionalUInt16Member(value, "bitDepth", context);

    if (!bitDepth)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            bitDepth.error());
    }

    audio.bitDepth = bitDepth.value();

    const auto sampleFormat =
        readOptionalStringMember(value, "sampleFormat", context);

    if (!sampleFormat)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            sampleFormat.error());
    }

    audio.sampleFormat = sampleFormat.value();

    const auto bitrate =
        readOptionalUInt64Member(value, "bitrateBitsPerSecond", context);

    if (!bitrate)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            bitrate.error());
    }

    audio.bitrateBitsPerSecond = bitrate.value();

    const auto duration =
        readOptionalInt64Member(value, "duration", context);

    if (!duration)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            duration.error());
    }

    if (duration.value().has_value())
    {
        audio.duration = core::types::TimeValue::fromTicks(*duration.value());
    }

    if (const JsonValue *member = value.find("timebase"))
    {
        const auto timebase =
            readTimebaseValue(*member, childContext(context, "timebase"));

        if (!timebase)
        {
            return core::errors::Result<
                media::AudioStreamMetadata>::failure(timebase.error());
        }

        audio.timebase = timebase.value();
    }

    const auto sampleCount =
        readOptionalInt64Member(value, "sampleCount", context);

    if (!sampleCount)
    {
        return core::errors::Result<media::AudioStreamMetadata>::failure(
            sampleCount.error());
    }

    audio.sampleCount = sampleCount.value();

    return core::errors::Result<media::AudioStreamMetadata>::success(audio);
}

core::errors::Result<media::MediaStream>
readStreamValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::MediaStream>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"index", "type", "codec", "language", "title", "duration",
         "bitrateBitsPerSecond", "status", "video", "audio"},
        context);

    if (!unknown)
    {
        return core::errors::Result<media::MediaStream>::failure(
            unknown.error());
    }

    media::MediaStream stream;

    const auto indexMember = requireMember(value, "index", context);

    if (!indexMember)
    {
        return core::errors::Result<media::MediaStream>::failure(
            indexMember.error());
    }

    const auto index =
        readUInt32(*indexMember.value(), childContext(context, "index"));

    if (!index)
    {
        return core::errors::Result<media::MediaStream>::failure(
            index.error());
    }

    stream.index = index.value();

    const auto typeText = readStringMember(value, "type", context);

    if (!typeText)
    {
        return core::errors::Result<media::MediaStream>::failure(
            typeText.error());
    }

    const auto type = detail::parseStreamType(typeText.value());

    if (!type)
    {
        return core::errors::Result<media::MediaStream>::failure(
            type.error());
    }

    stream.type = type.value();

    if (const JsonValue *member = value.find("codec"))
    {
        const auto codec =
            readCodecValue(*member, childContext(context, "codec"));

        if (!codec)
        {
            return core::errors::Result<media::MediaStream>::failure(
                codec.error());
        }

        stream.codec = codec.value();
    }

    const auto language =
        readOptionalStringMember(value, "language", context);

    if (!language)
    {
        return core::errors::Result<media::MediaStream>::failure(
            language.error());
    }

    stream.language = language.value();

    const auto title = readOptionalStringMember(value, "title", context);

    if (!title)
    {
        return core::errors::Result<media::MediaStream>::failure(
            title.error());
    }

    stream.title = title.value();

    const auto duration =
        readOptionalInt64Member(value, "duration", context);

    if (!duration)
    {
        return core::errors::Result<media::MediaStream>::failure(
            duration.error());
    }

    if (duration.value().has_value())
    {
        stream.duration = core::types::TimeValue::fromTicks(*duration.value());
    }

    const auto bitrate =
        readOptionalUInt64Member(value, "bitrateBitsPerSecond", context);

    if (!bitrate)
    {
        return core::errors::Result<media::MediaStream>::failure(
            bitrate.error());
    }

    stream.bitrateBitsPerSecond = bitrate.value();

    const auto statusText = readStringMember(value, "status", context);

    if (!statusText)
    {
        return core::errors::Result<media::MediaStream>::failure(
            statusText.error());
    }

    const auto status = detail::parseMetadataStatus(statusText.value());

    if (!status)
    {
        return core::errors::Result<media::MediaStream>::failure(
            status.error());
    }

    stream.status = status.value();

    if (const JsonValue *member = value.find("video"))
    {
        const auto video =
            readVideoMetadataValue(*member, childContext(context, "video"));

        if (!video)
        {
            return core::errors::Result<media::MediaStream>::failure(
                video.error());
        }

        stream.video = video.value();
    }

    if (const JsonValue *member = value.find("audio"))
    {
        const auto audio =
            readAudioMetadataValue(*member, childContext(context, "audio"));

        if (!audio)
        {
            return core::errors::Result<media::MediaStream>::failure(
                audio.error());
        }

        stream.audio = audio.value();
    }

    return core::errors::Result<media::MediaStream>::success(stream);
}

core::errors::Result<media::MediaLocation>
readLocationValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::MediaLocation>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value, {"originalPath", "currentPath", "availability"}, context);

    if (!unknown)
    {
        return core::errors::Result<media::MediaLocation>::failure(
            unknown.error());
    }

    const auto originalMember = requireMember(value, "originalPath", context);

    if (!originalMember)
    {
        return core::errors::Result<media::MediaLocation>::failure(
            originalMember.error());
    }

    const auto currentMember = requireMember(value, "currentPath", context);

    if (!currentMember)
    {
        return core::errors::Result<media::MediaLocation>::failure(
            currentMember.error());
    }

    const auto original = readPathValue(
        *originalMember.value(), childContext(context, "originalPath"));

    if (!original)
    {
        return core::errors::Result<media::MediaLocation>::failure(
            original.error());
    }

    const auto current = readPathValue(
        *currentMember.value(), childContext(context, "currentPath"));

    if (!current)
    {
        return core::errors::Result<media::MediaLocation>::failure(
            current.error());
    }

    const auto availabilityText =
        readStringMember(value, "availability", context);

    if (!availabilityText)
    {
        return core::errors::Result<media::MediaLocation>::failure(
            availabilityText.error());
    }

    const auto availability =
        detail::parseMediaAvailability(availabilityText.value());

    if (!availability)
    {
        return core::errors::Result<media::MediaLocation>::failure(
            availability.error());
    }

    const auto location = media::MediaLocation::create(
        original.value(), current.value(), availability.value());

    if (!location)
    {
        return domainFailure<media::MediaLocation>(location.error());
    }

    return core::errors::Result<media::MediaLocation>::success(
        location.value());
}

core::errors::Result<media::MediaFileIdentity>
readFileIdentityValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::MediaFileIdentity>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value, {"sizeBytes", "lastModified", "canonicalPath", "fingerprint"},
        context);

    if (!unknown)
    {
        return core::errors::Result<media::MediaFileIdentity>::failure(
            unknown.error());
    }

    media::MediaFileIdentity identity;

    const auto size = readOptionalUInt64Member(value, "sizeBytes", context);

    if (!size)
    {
        return core::errors::Result<media::MediaFileIdentity>::failure(
            size.error());
    }

    identity.sizeBytes = size.value();

    if (const JsonValue *member = value.find("lastModified"))
    {
        const auto modified =
            readWallClockValue(*member,
                               childContext(context, "lastModified"));

        if (!modified)
        {
            return core::errors::Result<media::MediaFileIdentity>::failure(
                modified.error());
        }

        identity.lastModified = modified.value();
    }

    const auto canonicalPath =
        readOptionalStringMember(value, "canonicalPath", context);

    if (!canonicalPath)
    {
        return core::errors::Result<media::MediaFileIdentity>::failure(
            canonicalPath.error());
    }

    identity.canonicalPath = canonicalPath.value();

    const auto fingerprint =
        readOptionalStringMember(value, "fingerprint", context);

    if (!fingerprint)
    {
        return core::errors::Result<media::MediaFileIdentity>::failure(
            fingerprint.error());
    }

    identity.fingerprint = fingerprint.value();

    return core::errors::Result<media::MediaFileIdentity>::success(identity);
}

core::errors::Result<media::MediaSource>
readSourceValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::MediaSource>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"id", "originalFileName", "sourceType", "category", "location",
         "fileIdentity", "format", "duration", "status", "image", "streams"},
        context);

    if (!unknown)
    {
        return core::errors::Result<media::MediaSource>::failure(
            unknown.error());
    }

    const auto idText = readStringMember(value, "id", context);

    if (!idText)
    {
        return core::errors::Result<media::MediaSource>::failure(
            idText.error());
    }

    const auto parsedUuid = core::uuid::Uuid::parse(idText.value());

    if (!parsedUuid)
    {
        return invalid<media::MediaSource>(childContext(context, "id"),
                                           "invalid media source identity");
    }

    const auto id =
        core::types::MediaSourceId::fromUuid(parsedUuid.value());

    if (!id)
    {
        return invalid<media::MediaSource>(childContext(context, "id"),
                                           "media source identity must not be "
                                           "Nil");
    }

    media::MediaSourceInfo info;
    const auto fileName =
        readStringMember(value, "originalFileName", context);

    if (!fileName)
    {
        return core::errors::Result<media::MediaSource>::failure(
            fileName.error());
    }

    info.originalFileName = fileName.value();

    const auto sourceTypeText =
        readStringMember(value, "sourceType", context);

    if (!sourceTypeText)
    {
        return core::errors::Result<media::MediaSource>::failure(
            sourceTypeText.error());
    }

    const auto sourceType =
        detail::parseMediaSourceType(sourceTypeText.value());

    if (!sourceType)
    {
        return core::errors::Result<media::MediaSource>::failure(
            sourceType.error());
    }

    info.sourceType = sourceType.value();

    const auto categoryText =
        readStringMember(value, "category", context);

    if (!categoryText)
    {
        return core::errors::Result<media::MediaSource>::failure(
            categoryText.error());
    }

    const auto category = detail::parseMediaCategory(categoryText.value());

    if (!category)
    {
        return core::errors::Result<media::MediaSource>::failure(
            category.error());
    }

    info.category = category.value();

    const auto locationMember = requireMember(value, "location", context);

    if (!locationMember)
    {
        return core::errors::Result<media::MediaSource>::failure(
            locationMember.error());
    }

    const auto location = readLocationValue(
        *locationMember.value(), childContext(context, "location"));

    if (!location)
    {
        return core::errors::Result<media::MediaSource>::failure(
            location.error());
    }

    info.location = location.value();

    const auto identityMember =
        requireMember(value, "fileIdentity", context);

    if (!identityMember)
    {
        return core::errors::Result<media::MediaSource>::failure(
            identityMember.error());
    }

    const auto identity = readFileIdentityValue(
        *identityMember.value(), childContext(context, "fileIdentity"));

    if (!identity)
    {
        return core::errors::Result<media::MediaSource>::failure(
            identity.error());
    }

    info.fileIdentity = identity.value();

    if (const JsonValue *member = value.find("format"))
    {
        const auto format =
            readMediaFormatValue(*member, childContext(context, "format"));

        if (!format)
        {
            return core::errors::Result<media::MediaSource>::failure(
                format.error());
        }

        info.format = format.value();
    }

    const auto duration =
        readOptionalInt64Member(value, "duration", context);

    if (!duration)
    {
        return core::errors::Result<media::MediaSource>::failure(
            duration.error());
    }

    if (duration.value().has_value())
    {
        info.duration = core::types::TimeValue::fromTicks(*duration.value());
    }

    const auto statusText = readStringMember(value, "status", context);

    if (!statusText)
    {
        return core::errors::Result<media::MediaSource>::failure(
            statusText.error());
    }

    const auto status = detail::parseMetadataStatus(statusText.value());

    if (!status)
    {
        return core::errors::Result<media::MediaSource>::failure(
            status.error());
    }

    info.status = status.value();

    if (const JsonValue *member = value.find("image"))
    {
        const auto image =
            readImageMetadataValue(*member, childContext(context, "image"));

        if (!image)
        {
            return core::errors::Result<media::MediaSource>::failure(
                image.error());
        }

        info.image = image.value();
    }

    const auto streamsMember = requireMember(value, "streams", context);

    if (!streamsMember)
    {
        return core::errors::Result<media::MediaSource>::failure(
            streamsMember.error());
    }

    if (!streamsMember.value()->isArray())
    {
        return invalid<media::MediaSource>(childContext(context, "streams"),
                                           "expected a JSON array");
    }

    for (std::size_t index = 0;
         index < streamsMember.value()->elements().size(); ++index)
    {
        const auto stream = readStreamValue(
            streamsMember.value()->elements()[index],
            arrayContext(childContext(context, "streams"), index));

        if (!stream)
        {
            return core::errors::Result<media::MediaSource>::failure(
                stream.error());
        }

        info.streams.push_back(stream.value());
    }

    const auto source = media::MediaSource::create(id.value(),
                                                   std::move(info));

    if (!source)
    {
        return domainFailure<media::MediaSource>(source.error());
    }

    return core::errors::Result<media::MediaSource>::success(
        source.value());
}

core::errors::Result<media::MediaCatalog>
readMediaCatalogValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<media::MediaCatalog>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(value, {"sources"}, context);

    if (!unknown)
    {
        return core::errors::Result<media::MediaCatalog>::failure(
            unknown.error());
    }

    const auto sourcesMember = requireMember(value, "sources", context);

    if (!sourcesMember)
    {
        return core::errors::Result<media::MediaCatalog>::failure(
            sourcesMember.error());
    }

    if (!sourcesMember.value()->isArray())
    {
        return invalid<media::MediaCatalog>(
            childContext(context, "sources"), "expected a JSON array");
    }

    media::MediaCatalog catalog;

    for (std::size_t index = 0;
         index < sourcesMember.value()->elements().size(); ++index)
    {
        const auto source = readSourceValue(
            sourcesMember.value()->elements()[index],
            arrayContext(childContext(context, "sources"), index));

        if (!source)
        {
            return core::errors::Result<media::MediaCatalog>::failure(
                source.error());
        }

        const auto added = catalog.addSource(source.value());

        if (!added)
        {
            return domainFailure<media::MediaCatalog>(added.error());
        }
    }

    return core::errors::Result<media::MediaCatalog>::success(
        std::move(catalog));
}

core::errors::Result<project::MediaBin>
readBinValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::MediaBin>::failure(
            object.error());
    }

    const auto unknown =
        checkUnknown(value, {"id", "name", "parentId"}, context);

    if (!unknown)
    {
        return core::errors::Result<project::MediaBin>::failure(
            unknown.error());
    }

    const auto idText = readStringMember(value, "id", context);

    if (!idText)
    {
        return core::errors::Result<project::MediaBin>::failure(
            idText.error());
    }

    const auto parsedUuid = core::uuid::Uuid::parse(idText.value());

    if (!parsedUuid)
    {
        return invalid<project::MediaBin>(childContext(context, "id"),
                                          "invalid bin identity");
    }

    const auto id = core::types::MediaBinId::fromUuid(parsedUuid.value());

    if (!id)
    {
        return invalid<project::MediaBin>(childContext(context, "id"),
                                          "bin identity must not be Nil");
    }

    const auto name = readStringMember(value, "name", context);

    if (!name)
    {
        return core::errors::Result<project::MediaBin>::failure(name.error());
    }

    const auto parentMember = requireMember(value, "parentId", context);

    if (!parentMember)
    {
        return core::errors::Result<project::MediaBin>::failure(
            parentMember.error());
    }

    std::optional<core::types::MediaBinId> parentId;

    if (!parentMember.value()->isNull())
    {
        const auto text = readString(
            *parentMember.value(), childContext(context, "parentId"));

        if (!text)
        {
            return core::errors::Result<project::MediaBin>::failure(
                text.error());
        }

        const auto parsedParent = core::uuid::Uuid::parse(text.value());

        if (!parsedParent)
        {
            return invalid<project::MediaBin>(
                childContext(context, "parentId"),
                "invalid parent bin identity");
        }

        const auto parent =
            core::types::MediaBinId::fromUuid(parsedParent.value());

        if (!parent)
        {
            return invalid<project::MediaBin>(
                childContext(context, "parentId"),
                "parent bin identity must not be Nil");
        }

        parentId = parent.value();
    }

    const auto bin =
        project::MediaBin::create(id.value(), name.value(), parentId);

    if (!bin)
    {
        return domainFailure<project::MediaBin>(bin.error());
    }

    return core::errors::Result<project::MediaBin>::success(bin.value());
}

core::errors::Result<project::MediaAsset>
readAssetValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::MediaAsset>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value, {"id", "sourceId", "displayName", "binId", "importedAt"},
        context);

    if (!unknown)
    {
        return core::errors::Result<project::MediaAsset>::failure(
            unknown.error());
    }

    const auto idText = readStringMember(value, "id", context);

    if (!idText)
    {
        return core::errors::Result<project::MediaAsset>::failure(
            idText.error());
    }

    const auto parsedUuid = core::uuid::Uuid::parse(idText.value());

    if (!parsedUuid)
    {
        return invalid<project::MediaAsset>(childContext(context, "id"),
                                            "invalid media asset identity");
    }

    const auto id = core::types::MediaId::fromUuid(parsedUuid.value());

    if (!id)
    {
        return invalid<project::MediaAsset>(childContext(context, "id"),
                                            "media asset identity must not be "
                                            "Nil");
    }

    const auto sourceIdText =
        readStringMember(value, "sourceId", context);

    if (!sourceIdText)
    {
        return core::errors::Result<project::MediaAsset>::failure(
            sourceIdText.error());
    }

    const auto parsedSourceUuid =
        core::uuid::Uuid::parse(sourceIdText.value());

    if (!parsedSourceUuid)
    {
        return invalid<project::MediaAsset>(
            childContext(context, "sourceId"),
            "invalid media source identity");
    }

    const auto sourceId =
        core::types::MediaSourceId::fromUuid(parsedSourceUuid.value());

    if (!sourceId)
    {
        return invalid<project::MediaAsset>(
            childContext(context, "sourceId"),
            "media source identity must not be Nil");
    }

    const auto displayName =
        readStringMember(value, "displayName", context);

    if (!displayName)
    {
        return core::errors::Result<project::MediaAsset>::failure(
            displayName.error());
    }

    const auto binIdText = readStringMember(value, "binId", context);

    if (!binIdText)
    {
        return core::errors::Result<project::MediaAsset>::failure(
            binIdText.error());
    }

    const auto parsedBinUuid = core::uuid::Uuid::parse(binIdText.value());

    if (!parsedBinUuid)
    {
        return invalid<project::MediaAsset>(childContext(context, "binId"),
                                            "invalid bin identity");
    }

    const auto binId =
        core::types::MediaBinId::fromUuid(parsedBinUuid.value());

    if (!binId)
    {
        return invalid<project::MediaAsset>(childContext(context, "binId"),
                                            "bin identity must not be Nil");
    }

    const auto importedMember = requireMember(value, "importedAt", context);

    if (!importedMember)
    {
        return core::errors::Result<project::MediaAsset>::failure(
            importedMember.error());
    }

    const auto importedAt = readWallClockValue(
        *importedMember.value(), childContext(context, "importedAt"));

    if (!importedAt)
    {
        return core::errors::Result<project::MediaAsset>::failure(
            importedAt.error());
    }

    project::MediaAssetInfo info;
    info.sourceId = sourceId.value();
    info.displayName = displayName.value();
    info.binId = binId.value();
    info.importedAt = importedAt.value();

    const auto asset =
        project::MediaAsset::create(id.value(), std::move(info));

    if (!asset)
    {
        return domainFailure<project::MediaAsset>(asset.error());
    }

    return core::errors::Result<project::MediaAsset>::success(asset.value());
}

core::errors::Result<project::MediaLibrary>
readMediaLibraryValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::MediaLibrary>::failure(
            object.error());
    }

    const auto unknown =
        checkUnknown(value, {"rootBinId", "bins", "assets"}, context);

    if (!unknown)
    {
        return core::errors::Result<project::MediaLibrary>::failure(
            unknown.error());
    }

    const auto rootIdText =
        readStringMember(value, "rootBinId", context);

    if (!rootIdText)
    {
        return core::errors::Result<project::MediaLibrary>::failure(
            rootIdText.error());
    }

    const auto parsedRootUuid =
        core::uuid::Uuid::parse(rootIdText.value());

    if (!parsedRootUuid)
    {
        return invalid<project::MediaLibrary>(
            childContext(context, "rootBinId"),
            "invalid root bin identity");
    }

    const auto rootBinId =
        core::types::MediaBinId::fromUuid(parsedRootUuid.value());

    if (!rootBinId)
    {
        return invalid<project::MediaLibrary>(
            childContext(context, "rootBinId"),
            "root bin identity must not be Nil");
    }

    const auto binsMember = requireMember(value, "bins", context);

    if (!binsMember)
    {
        return core::errors::Result<project::MediaLibrary>::failure(
            binsMember.error());
    }

    if (!binsMember.value()->isArray())
    {
        return invalid<project::MediaLibrary>(childContext(context, "bins"),
                                              "expected a JSON array");
    }

    std::vector<project::MediaBin> bins;

    for (std::size_t index = 0;
         index < binsMember.value()->elements().size(); ++index)
    {
        const auto bin = readBinValue(
            binsMember.value()->elements()[index],
            arrayContext(childContext(context, "bins"), index));

        if (!bin)
        {
            return core::errors::Result<project::MediaLibrary>::failure(
                bin.error());
        }

        bins.push_back(bin.value());
    }

    const auto assetsMember = requireMember(value, "assets", context);

    if (!assetsMember)
    {
        return core::errors::Result<project::MediaLibrary>::failure(
            assetsMember.error());
    }

    if (!assetsMember.value()->isArray())
    {
        return invalid<project::MediaLibrary>(childContext(context, "assets"),
                                              "expected a JSON array");
    }

    std::vector<project::MediaAsset> assets;

    for (std::size_t index = 0;
         index < assetsMember.value()->elements().size(); ++index)
    {
        const auto asset = readAssetValue(
            assetsMember.value()->elements()[index],
            arrayContext(childContext(context, "assets"), index));

        if (!asset)
        {
            return core::errors::Result<project::MediaLibrary>::failure(
                asset.error());
        }

        assets.push_back(asset.value());
    }

    const auto library = project::MediaLibrary::create(
        rootBinId.value(), std::move(bins), std::move(assets));

    if (!library)
    {
        return domainFailure<project::MediaLibrary>(library.error());
    }

    return core::errors::Result<project::MediaLibrary>::success(
        library.value());
}

core::errors::Result<project::ProjectMetadata>
readMetadataValue(const JsonValue &value,
                  const core::types::Version &formatVersion,
                  const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            object.error());
    }

    const auto unknown = checkUnknown(
        value,
        {"name", "createdAt", "modifiedAt", "applicationVersion",
         "description", "author"},
        context);

    if (!unknown)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            unknown.error());
    }

    const auto name = readStringMember(value, "name", context);

    if (!name)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            name.error());
    }

    const auto createdMember = requireMember(value, "createdAt", context);

    if (!createdMember)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            createdMember.error());
    }

    const auto created = readWallClockValue(
        *createdMember.value(), childContext(context, "createdAt"));

    if (!created)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            created.error());
    }

    const auto modifiedMember = requireMember(value, "modifiedAt", context);

    if (!modifiedMember)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            modifiedMember.error());
    }

    const auto modified = readWallClockValue(
        *modifiedMember.value(), childContext(context, "modifiedAt"));

    if (!modified)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            modified.error());
    }

    const auto applicationMember =
        requireMember(value, "applicationVersion", context);

    if (!applicationMember)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            applicationMember.error());
    }

    const auto applicationVersion = readVersion(
        *applicationMember.value(),
        childContext(context, "applicationVersion"));

    if (!applicationVersion)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            applicationVersion.error());
    }

    const auto description =
        readOptionalStringMember(value, "description", context);

    if (!description)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            description.error());
    }

    const auto author =
        readOptionalStringMember(value, "author", context);

    if (!author)
    {
        return core::errors::Result<project::ProjectMetadata>::failure(
            author.error());
    }

    const auto metadata = project::ProjectMetadata::create(
        name.value(), created.value(), modified.value(),
        applicationVersion.value(), formatVersion,
        description.value().value_or(std::string{}),
        author.value().value_or(std::string{}));

    if (!metadata)
    {
        return domainFailure<project::ProjectMetadata>(metadata.error());
    }

    return core::errors::Result<project::ProjectMetadata>::success(
        metadata.value());
}

core::errors::Result<project::ProjectSettings>
readSettingsValue(const JsonValue &value, const std::string &context)
{
    const auto object = requireObject(value, context);

    if (!object)
    {
        return core::errors::Result<project::ProjectSettings>::failure(
            object.error());
    }

    const auto unknown =
        checkUnknown(value, {"defaultSequence"}, context);

    if (!unknown)
    {
        return core::errors::Result<project::ProjectSettings>::failure(
            unknown.error());
    }

    const auto configMember =
        requireMember(value, "defaultSequence", context);

    if (!configMember)
    {
        return core::errors::Result<project::ProjectSettings>::failure(
            configMember.error());
    }

    const auto config = readSequenceConfigValue(
        *configMember.value(), childContext(context, "defaultSequence"));

    if (!config)
    {
        return core::errors::Result<project::ProjectSettings>::failure(
            config.error());
    }

    const auto settings = project::ProjectSettings::create(config.value());

    if (!settings)
    {
        return domainFailure<project::ProjectSettings>(settings.error());
    }

    return core::errors::Result<project::ProjectSettings>::success(
        settings.value());
}

core::errors::Result<std::string>
readProjectIdText(const JsonValue &project, const std::string &context)
{
    return readStringMember(project, "id", context);
}

} // namespace

core::errors::Result<ProjectLoadResult>
deserializeProject(std::string_view json)
{
    if (json.size() > kMaxProjectFileBytes)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            detail::ioError(core::errors::ErrorCode::ProjectFileTooLarge,
                            "Project file is too large",
                            "the input exceeds the accepted file size"));
    }

    detail::JsonLimits limits;
    limits.maxBytes = kMaxProjectFileBytes;
    limits.maxDepth = kMaxJsonNestingDepth;
    limits.maxStringBytes = kMaxJsonStringBytes;
    limits.maxCollectionElements = kMaxJsonCollectionElements;

    const auto parsed = detail::parseJson(json, limits);

    if (!parsed)
    {
        std::string detail = "JSON parse error at byte ";
        detail += std::to_string(parsed.error().offset);
        detail += ": ";
        detail += parsed.error().message;

        return core::errors::Result<ProjectLoadResult>::failure(detail::ioError(
            core::errors::ErrorCode::ProjectFileInvalid,
            "Invalid project file", std::move(detail)));
    }

    const JsonValue &root = parsed.value();
    const auto rootObject = requireObject(root, "$");

    if (!rootObject)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            rootObject.error());
    }

    const auto unknown = checkUnknown(
        root, {"format", "formatVersion", "project"}, "$");

    if (!unknown)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            unknown.error());
    }

    const auto formatText = readStringMember(root, "format", "$");

    if (!formatText)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            formatText.error());
    }

    if (formatText.value() != kFormatName)
    {
        return invalid<ProjectLoadResult>(
            "$.format", "expected the '" + std::string(kFormatName) +
                            "' project format");
    }

    const auto versionMember = requireMember(root, "formatVersion", "$");

    if (!versionMember)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            versionMember.error());
    }

    const auto formatVersion = readVersion(
        *versionMember.value(), "$.formatVersion");

    if (!formatVersion)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            formatVersion.error());
    }

    if (formatVersion.value().major() != kProjectFormatVersion.major() ||
        formatVersion.value().minor() != kProjectFormatVersion.minor())
    {
        return unsupportedVersion<ProjectLoadResult>(
            formatVersion.value().toString());
    }

    const auto projectMember = requireMember(root, "project", "$");

    if (!projectMember)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            projectMember.error());
    }

    const auto projectObject =
        requireObject(*projectMember.value(), "$.project");

    if (!projectObject)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            projectObject.error());
    }

    const auto unknownProject = checkUnknown(
        *projectMember.value(),
        {"id", "metadata", "settings", "sequences", "mediaLibrary",
         "mediaCatalog"},
        "$.project");

    if (!unknownProject)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            unknownProject.error());
    }

    const auto idText = readProjectIdText(*projectMember.value(), "$.project");

    if (!idText)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            idText.error());
    }

    const auto parsedId = core::uuid::Uuid::parse(idText.value());

    if (!parsedId)
    {
        return invalid<ProjectLoadResult>("$.project.id",
                                          "invalid project identity");
    }

    const auto projectId =
        core::types::ProjectId::fromUuid(parsedId.value());

    if (!projectId)
    {
        return invalid<ProjectLoadResult>("$.project.id",
                                          "project identity must not be Nil");
    }

    const auto metadataMember =
        requireMember(*projectMember.value(), "metadata", "$.project");

    if (!metadataMember)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            metadataMember.error());
    }

    const auto metadata = readMetadataValue(
        *metadataMember.value(), formatVersion.value(), "$.project.metadata");

    if (!metadata)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            metadata.error());
    }

    const auto settingsMember =
        requireMember(*projectMember.value(), "settings", "$.project");

    if (!settingsMember)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            settingsMember.error());
    }

    const auto settings = readSettingsValue(
        *settingsMember.value(), "$.project.settings");

    if (!settings)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            settings.error());
    }

    const auto sequencesMember =
        requireMember(*projectMember.value(), "sequences", "$.project");

    if (!sequencesMember)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            sequencesMember.error());
    }

    const auto sequences = readSequencesValue(
        *sequencesMember.value(), "$.project.sequences");

    if (!sequences)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            sequences.error());
    }

    const auto libraryMember =
        requireMember(*projectMember.value(), "mediaLibrary", "$.project");

    if (!libraryMember)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            libraryMember.error());
    }

    const auto library = readMediaLibraryValue(
        *libraryMember.value(), "$.project.mediaLibrary");

    if (!library)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            library.error());
    }

    const auto catalogMember =
        requireMember(*projectMember.value(), "mediaCatalog", "$.project");

    if (!catalogMember)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            catalogMember.error());
    }

    const auto catalog = readMediaCatalogValue(
        *catalogMember.value(), "$.project.mediaCatalog");

    if (!catalog)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            catalog.error());
    }

    const auto document = project::ProjectDocument::create(
        projectId.value(), metadata.value(), settings.value(),
        sequences.value(), library.value(), catalog.value());

    if (!document)
    {
        return domainFailure<ProjectLoadResult>(document.error());
    }

    ValidationReport report = validateProject(document.value());

    if (report.hasErrors())
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            detail::ioError(core::errors::ErrorCode::ProjectFileInvalid,
                            "Project file validation failed",
                            issueText(report)));
    }

    ProjectLoadResult result{document.value(), std::move(report)};
    return core::errors::Result<ProjectLoadResult>::success(std::move(result));
}

} // namespace keymist::project_io
