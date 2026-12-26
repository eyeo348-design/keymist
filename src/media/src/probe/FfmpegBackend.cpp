#include "keymist/media/probe/FfmpegBackend.h"

#ifdef KEYMIST_HAS_FFMPEG

#include "keymist/media/ffmpeg/FfmpegRuntime.h"

#include "../ffmpeg/FfmpegRaii.h"
#include "../ffmpeg/FfmpegRuntimeInternal.h"
#include "ProbeNormalizationSupport.h"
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
#include "keymist/core/video/VideoFormat.h"
#include "keymist/core/video/VideoResolution.h"
#include "keymist/media/AudioStreamMetadata.h"
#include "keymist/media/MediaFormat.h"
#include "keymist/media/MediaStream.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/media/VideoStreamMetadata.h"
#include "keymist/media/probe/ProbeError.h"
#include "keymist/media/probe/ProbedMedia.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavcodec/codec_desc.h>
#include <libavcodec/codec_id.h>
#include <libavcodec/codec_par.h>
#include <libavcodec/packet.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/display.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <libavutil/log.h>
#include <libavutil/pixdesc.h>
#include <libavutil/pixfmt.h>
#include <libavutil/samplefmt.h>
#include <libavutil/version.h>
}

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

// Bounded amounts of data and time that avformat_find_stream_info() may use.
// These options keep malformed or unusual containers from turning metadata
// probing into a full-file scan. They are deliberately modest for low-to-mid
// range hardware.
constexpr int64_t kProbeSizeBytes = 2 * 1024 * 1024;
constexpr int64_t kAnalyzeDurationMicros = 2 * 1000 * 1000;
constexpr std::int64_t kProjectTicksPerSecond = 240000;

Result<ProbeBackendResponse, ProbeFailure>
failureResult(ProbeFailureKind kind, const std::filesystem::path &path,
              std::string message, std::string detail)
{
    return Result<ProbeBackendResponse, ProbeFailure>::failure(
        makeProbeFailure(kind, path, std::move(message), std::move(detail)));
}

bool isValidUtf8(std::string_view text) noexcept
{
    std::size_t index = 0;

    while (index < text.size())
    {
        const unsigned char first =
            static_cast<unsigned char>(text[index]);

        if (first <= 0x7FU)
        {
            ++index;
            continue;
        }

        std::size_t continuationCount = 0;
        std::uint32_t codePoint = 0;

        if (first >= 0xC2U && first <= 0xDFU)
        {
            continuationCount = 1;
            codePoint = first & 0x1FU;
        }
        else if (first >= 0xE0U && first <= 0xEFU)
        {
            continuationCount = 2;
            codePoint = first & 0x0FU;
        }
        else if (first >= 0xF0U && first <= 0xF4U)
        {
            continuationCount = 3;
            codePoint = first & 0x07U;
        }
        else
        {
            return false;
        }

        if (index + continuationCount >= text.size())
        {
            return false;
        }

        for (std::size_t offset = 1; offset <= continuationCount; ++offset)
        {
            const unsigned char next =
                static_cast<unsigned char>(text[index + offset]);

            if ((next & 0xC0U) != 0x80U)
            {
                return false;
            }

            codePoint = (codePoint << 6) | (next & 0x3FU);
        }

        if ((continuationCount == 2 && codePoint < 0x800U) ||
            (continuationCount == 3 && codePoint < 0x10000U) ||
            codePoint > 0x10FFFFU ||
            (codePoint >= 0xD800U && codePoint <= 0xDFFFU))
        {
            return false;
        }

        index += continuationCount + 1;
    }

    return true;
}

bool isUsableText(std::string_view text)
{
    return !text.empty() && text != "N/A" && text != "n/a" &&
           isValidUtf8(text) && isValidMetadataText(text);
}

std::optional<std::string> usableText(std::string_view text)
{
    if (!isUsableText(text))
    {
        return std::nullopt;
    }

    return std::string(text);
}

bool textMentionsTruncation(std::string_view text)
{
    const std::string lower = detail::lowerAscii(text);

    return lower.find("truncated") != std::string::npos ||
           lower.find("partial file") != std::string::npos ||
           lower.find("partial data") != std::string::npos ||
           lower.find("moov atom not found") != std::string::npos ||
           lower.find("unexpected end") != std::string::npos ||
           lower.find("end of file") != std::string::npos ||
           lower.find("eof") != std::string::npos;
}

ProbeFailureKind failureKindForError(int errorCode, std::string_view context)
{
    const ffmpeg::ErrorCategory category = ffmpeg::classifyError(errorCode);

    switch (category)
    {
    case ffmpeg::ErrorCategory::None:
    case ffmpeg::ErrorCategory::Unknown:
        return ProbeFailureKind::BackendFailure;
    case ffmpeg::ErrorCategory::Internal:
        return ProbeFailureKind::InternalFailure;
    case ffmpeg::ErrorCategory::InvalidMedia:
    case ffmpeg::ErrorCategory::CorruptMedia:
        return textMentionsTruncation(context)
                   ? ProbeFailureKind::TruncatedMedia
                   : ProbeFailureKind::CorruptMedia;
    case ffmpeg::ErrorCategory::UnsupportedFormat:
    case ffmpeg::ErrorCategory::UnsupportedCodec:
        return ProbeFailureKind::UnsupportedFormat;
    case ffmpeg::ErrorCategory::MissingFfmpeg:
        return ProbeFailureKind::BackendUnavailable;
    case ffmpeg::ErrorCategory::FileAccess:
        if (errorCode == AVERROR(ENOENT) || errorCode == AVERROR(ENOTDIR))
        {
            return ProbeFailureKind::FileNotFound;
        }
        if (errorCode == AVERROR(EACCES) || errorCode == AVERROR(EPERM))
        {
            return ProbeFailureKind::AccessDenied;
        }
        return ProbeFailureKind::FileReadFailed;
    case ffmpeg::ErrorCategory::ResourceExhausted:
        return ProbeFailureKind::ResourceExhausted;
    case ffmpeg::ErrorCategory::Cancelled:
        return ProbeFailureKind::Cancelled;
    case ffmpeg::ErrorCategory::Timeout:
        return ProbeFailureKind::BackendTimeout;
    case ffmpeg::ErrorCategory::EndOfFile:
        return ProbeFailureKind::TruncatedMedia;
    }

    return ProbeFailureKind::BackendFailure;
}

Result<ProbeBackendResponse, ProbeFailure>
ffmpegFailure(int errorCode, const std::filesystem::path &path,
              std::string message, std::string_view operation,
              std::string_view context = {})
{
    const std::string errorText = ffmpeg::describeError(errorCode);
    std::string combinedContext;
    combinedContext.reserve(context.size() + 1 + errorText.size());
    combinedContext.append(context);
    combinedContext.push_back(' ');
    combinedContext.append(errorText);

    const ProbeFailureKind kind =
        failureKindForError(errorCode, combinedContext);

    std::string detail = errorText;
    if (!operation.empty())
    {
        detail = std::string(operation) + ": " + detail;
    }
    if (!context.empty() && detail.find(context) == std::string::npos)
    {
        detail += " (" + std::string(context) + ")";
    }

    return failureResult(kind, path, std::move(message),
                         detail::sanitizeDiagnostic(detail, 1024));
}

// State passed as the AVIO interrupt callback's opaque pointer. It lives on the
// stack for the entire open/find_stream_info lifetime, so FFmpeg can only call
// it while the stack frame is alive and no heap or shared state is involved.
struct InterruptState
{
    const ProbeCancellationToken *cancellation = nullptr;
    std::chrono::steady_clock::time_point deadline{};
    std::atomic<bool> cancelled{false};
    std::atomic<bool> timedOut{false};

    bool shouldInterrupt() noexcept
    {
        if (cancellation != nullptr &&
            cancellation->isCancellationRequested())
        {
            cancelled.store(true, std::memory_order_release);
            return true;
        }

        if (std::chrono::steady_clock::now() >= deadline)
        {
            timedOut.store(true, std::memory_order_release);
            return true;
        }

        return false;
    }

    int callback() noexcept
    {
        return shouldInterrupt() ? 1 : 0;
    }
};

int interruptCallback(void *opaque)
{
    if (opaque == nullptr)
    {
        return 0;
    }

    return static_cast<InterruptState *>(opaque)->callback();
}

std::chrono::steady_clock::time_point
deadlineFor(std::chrono::milliseconds timeout) noexcept
{
    const auto now = std::chrono::steady_clock::now();
    const auto remainingToMax =
        std::chrono::steady_clock::time_point::max() - now;
    const auto requested =
        std::chrono::duration_cast<std::chrono::steady_clock::duration>(
            timeout);

    if (requested >= remainingToMax)
    {
        return std::chrono::steady_clock::time_point::max();
    }

    return now + requested;
}

Result<ProbeBackendResponse, ProbeFailure>
interruptionFailure(const InterruptState &state,
                    const ProbeCancellationToken &cancellation,
                    const std::filesystem::path &path,
                    std::chrono::milliseconds timeout)
{
    if (state.cancelled.load(std::memory_order_acquire) ||
        cancellation.isCancellationRequested())
    {
        return failureResult(
            ProbeFailureKind::Cancelled, path, "Probe operation was cancelled",
            "cancellation was requested while FFmpeg was inspecting the media");
    }

    return failureResult(
        ProbeFailureKind::BackendTimeout, path, "Probe operation timed out",
        "the configured " + std::to_string(timeout.count()) +
            " ms timeout expired while FFmpeg was inspecting the media");
}

bool interruptionRequested(const InterruptState &state,
                           const ProbeCancellationToken &cancellation,
                           int errorCode) noexcept
{
    if (state.cancelled.load(std::memory_order_acquire) ||
        cancellation.isCancellationRequested())
    {
        return true;
    }

    if (state.timedOut.load(std::memory_order_acquire))
    {
        return true;
    }

    return errorCode == AVERROR_EXIT;
}

std::optional<Timebase> timebaseFromRational(AVRational rational)
{
    if (rational.num <= 0 || rational.den <= 0)
    {
        return std::nullopt;
    }

    if (rational.num > std::numeric_limits<std::int32_t>::max() ||
        rational.den > std::numeric_limits<std::int32_t>::max())
    {
        return std::nullopt;
    }

    const auto value = core::types::Rational::fromFraction(
        static_cast<std::int32_t>(rational.num),
        static_cast<std::int32_t>(rational.den));

    if (!value)
    {
        return std::nullopt;
    }

    const auto timebase = Timebase::fromSecondsPerTick(value.value());
    return timebase ? std::optional<Timebase>(timebase.value()) : std::nullopt;
}

std::optional<FrameRate> frameRateFromRational(AVRational rational)
{
    if (rational.num <= 0 || rational.den <= 0 ||
        rational.num > std::numeric_limits<std::int32_t>::max() ||
        rational.den > std::numeric_limits<std::int32_t>::max())
    {
        return std::nullopt;
    }

    const auto value = FrameRate::fromFraction(
        static_cast<std::int32_t>(rational.num),
        static_cast<std::int32_t>(rational.den));

    return value ? std::optional<FrameRate>(value.value()) : std::nullopt;
}

std::optional<core::video::PixelAspectRatio>
pixelAspectRatioFromRational(AVRational rational)
{
    if (rational.num <= 0 || rational.den <= 0 ||
        rational.num > std::numeric_limits<std::int32_t>::max() ||
        rational.den > std::numeric_limits<std::int32_t>::max())
    {
        return std::nullopt;
    }

    const auto value = core::video::PixelAspectRatio::fromFraction(
        static_cast<std::int32_t>(rational.num),
        static_cast<std::int32_t>(rational.den));

    return value
               ? std::optional<core::video::PixelAspectRatio>(value.value())
               : std::nullopt;
}

std::int64_t greatestCommonDivisor(std::int64_t a, std::int64_t b) noexcept
{
    if (a < 0)
    {
        a = -a;
    }
    if (b < 0)
    {
        b = -b;
    }
    while (b != 0)
    {
        const std::int64_t remainder = a % b;
        a = b;
        b = remainder;
    }
    return a;
}

// Tests whether ticks * (numerator / denominator) seconds is exactly
// representable in Keymist's 240 kHz project ticks. Divides out common factors
// before checking divisibility so no intermediate product can overflow 64 bits.
bool conversionIsExact(std::int64_t ticks, std::int64_t numerator,
                       std::int64_t denominator)
{
    if (ticks == 0)
    {
        return true;
    }

    if (numerator <= 0 || denominator <= 0)
    {
        return false;
    }

    const std::int64_t withProjectScale =
        greatestCommonDivisor(denominator, kProjectTicksPerSecond);
    const std::int64_t reducedDenominator = denominator / withProjectScale;
    if (reducedDenominator == 1)
    {
        return true;
    }

    const std::int64_t withNumerator =
        greatestCommonDivisor(reducedDenominator, numerator);
    const std::int64_t remainingDivisor = reducedDenominator / withNumerator;
    return ticks % remainingDivisor == 0;
}

std::optional<TimeValue>
convertTicksToTime(std::int64_t ticks, const Timebase &source, bool &inexact,
                   bool allowNegative = false)
{
    inexact = false;

    if (!allowNegative && ticks < 0)
    {
        return std::nullopt;
    }

    const auto converted = core::time::convertTicks(
        ticks, source, Timebase::project(),
        core::time::RoundingPolicy::Nearest);

    if (!converted)
    {
        return std::nullopt;
    }

    if (!allowNegative && converted.value() < 0)
    {
        return std::nullopt;
    }

    const auto &secondsPerTick = source.secondsPerTick();
    inexact = !conversionIsExact(ticks, secondsPerTick.numerator(),
                                 secondsPerTick.denominator());
    return TimeValue::fromTicks(converted.value());
}

std::optional<TimeValue> formatDuration(const AVFormatContext *context,
                                        bool &inexact)
{
    inexact = false;

    if (context == nullptr || context->duration == AV_NOPTS_VALUE ||
        context->duration < 0)
    {
        return std::nullopt;
    }

    const auto microsecondTicks = core::types::Rational::fromFraction(
        1, AV_TIME_BASE);
    if (!microsecondTicks)
    {
        return std::nullopt;
    }

    const auto timebase =
        Timebase::fromSecondsPerTick(microsecondTicks.value());
    if (!timebase)
    {
        return std::nullopt;
    }

    return convertTicksToTime(context->duration, timebase.value(), inexact);
}

std::optional<TimeValue> streamDuration(const AVStream *stream, bool &inexact)
{
    inexact = false;

    if (stream == nullptr || stream->duration == AV_NOPTS_VALUE ||
        stream->duration < 0)
    {
        return std::nullopt;
    }

    const std::optional<Timebase> timebase =
        timebaseFromRational(stream->time_base);

    if (!timebase.has_value())
    {
        return std::nullopt;
    }

    return convertTicksToTime(stream->duration, *timebase, inexact);
}

std::optional<TimeRange>
streamTimeRange(const AVStream *stream,
                const std::optional<TimeValue> &duration)
{
    if (stream == nullptr || !duration.has_value() ||
        stream->start_time == AV_NOPTS_VALUE)
    {
        return std::nullopt;
    }

    const std::optional<Timebase> timebase =
        timebaseFromRational(stream->time_base);

    if (!timebase.has_value())
    {
        return std::nullopt;
    }

    bool inexact = false;
    const std::optional<TimeValue> start =
        convertTicksToTime(stream->start_time, *timebase, inexact, true);

    if (!start.has_value())
    {
        return std::nullopt;
    }

    const auto range = TimeRange::fromStartAndDuration(*start, *duration);
    return range ? std::optional<TimeRange>(range.value()) : std::nullopt;
}

std::optional<core::video::VideoScan> scanFromFieldOrder(AVFieldOrder order)
{
    switch (order)
    {
    case AV_FIELD_PROGRESSIVE:
        return core::video::VideoScan::progressive();
    case AV_FIELD_TT:
    {
        const auto scan = core::video::VideoScan::interlaced(
            core::video::FieldOrder::TopFieldFirst);
        return scan ? std::optional<core::video::VideoScan>(scan.value())
                    : std::nullopt;
    }
    case AV_FIELD_BB:
    {
        const auto scan = core::video::VideoScan::interlaced(
            core::video::FieldOrder::BottomFieldFirst);
        return scan ? std::optional<core::video::VideoScan>(scan.value())
                    : std::nullopt;
    }
    case AV_FIELD_UNKNOWN:
    case AV_FIELD_TB:
    case AV_FIELD_BT:
        return std::nullopt;
    }

    return std::nullopt;
}

std::optional<MatrixCoefficients> matrixFromColorSpace(AVColorSpace space)
{
    switch (space)
    {
    case AVCOL_SPC_RGB:
        return MatrixCoefficients::Identity;
    case AVCOL_SPC_BT709:
        return MatrixCoefficients::Bt709;
    case AVCOL_SPC_BT470BG:
    case AVCOL_SPC_SMPTE170M:
        return MatrixCoefficients::Bt601;
    case AVCOL_SPC_BT2020_NCL:
    case AVCOL_SPC_BT2020_CL:
        return MatrixCoefficients::Bt2020NonConstant;
    default:
        return std::nullopt;
    }
}

std::optional<ColorRange> rangeFromColorRange(AVColorRange range)
{
    switch (range)
    {
    case AVCOL_RANGE_MPEG:
        return ColorRange::Limited;
    case AVCOL_RANGE_JPEG:
        return ColorRange::Full;
    default:
        return std::nullopt;
    }
}

std::optional<core::video::Colorimetry> colorimetryFromPrimariesAndTransfer(
    AVColorPrimaries primaries, AVColorTransferCharacteristic transfer)
{
    if (primaries == AVCOL_PRI_BT2020 &&
        (transfer == AVCOL_TRC_SMPTE2084 || transfer == AVCOL_TRC_SMPTE428))
    {
        return core::video::Colorimetry::Bt2100Pq;
    }

    if (primaries == AVCOL_PRI_BT2020 &&
        transfer == AVCOL_TRC_ARIB_STD_B67)
    {
        return core::video::Colorimetry::Bt2100Hlg;
    }

    if (primaries == AVCOL_PRI_BT2020)
    {
        return core::video::Colorimetry::Bt2020;
    }

    if (primaries == AVCOL_PRI_BT709 || transfer == AVCOL_TRC_BT709)
    {
        return core::video::Colorimetry::Bt709;
    }

    return std::nullopt;
}

ColorMetadata colorFromCodecParameters(const AVCodecParameters *parameters)
{
    ColorMetadata color;

    if (parameters == nullptr)
    {
        return color;
    }

    color.matrix = matrixFromColorSpace(parameters->color_space);
    color.range = rangeFromColorRange(parameters->color_range);
    color.colorimetry = colorimetryFromPrimariesAndTransfer(
        parameters->color_primaries, parameters->color_trc);

    return color;
}

std::optional<std::uint16_t>
bitDepthFromCodecParameters(const AVCodecParameters *parameters)
{
    if (parameters == nullptr)
    {
        return std::nullopt;
    }

    std::int64_t depth = parameters->bits_per_raw_sample;

    if (depth <= 0 && parameters->codec_type == AVMEDIA_TYPE_VIDEO &&
        parameters->format > AV_PIX_FMT_NONE &&
        parameters->format < AV_PIX_FMT_NB)
    {
        // For software video codecs that do not populate bits_per_raw_sample,
        // the pixel format descriptor is the authoritative component depth.
        // (bits_per_coded_sample is a coded-stream approximation and is, for
        // example, 24 for 8-bit MPEG-4 Part 2.)
        if (const AVPixFmtDescriptor *descriptor = av_pix_fmt_desc_get(
                static_cast<AVPixelFormat>(parameters->format));
            descriptor != nullptr &&
            (descriptor->flags & AV_PIX_FMT_FLAG_HWACCEL) == 0)
        {
            for (int component = 0; component < descriptor->nb_components;
                 ++component)
            {
                depth = std::max<std::int64_t>(
                    depth, descriptor->comp[component].depth);
            }
        }
    }

    if (depth <= 0)
    {
        depth = parameters->bits_per_coded_sample;
    }

    if (depth <= 0 || depth > 64)
    {
        return std::nullopt;
    }

    return static_cast<std::uint16_t>(depth);
}

std::optional<std::string> pixelFormatName(const AVCodecParameters *parameters)
{
    if (parameters == nullptr || parameters->format <= AV_PIX_FMT_NONE ||
        parameters->format >= AV_PIX_FMT_NB)
    {
        return std::nullopt;
    }

    const AVPixFmtDescriptor *descriptor = av_pix_fmt_desc_get(
        static_cast<AVPixelFormat>(parameters->format));

    if (descriptor != nullptr && descriptor->name != nullptr)
    {
        if (const std::optional<std::string> name =
                usableText(descriptor->name);
            name.has_value())
        {
            return name;
        }
    }

    const char *name =
        av_get_pix_fmt_name(static_cast<AVPixelFormat>(parameters->format));
    return name != nullptr ? usableText(name) : std::nullopt;
}

std::optional<std::string> sampleFormatName(const AVCodecParameters *parameters)
{
    if (parameters == nullptr || parameters->format <= AV_SAMPLE_FMT_NONE ||
        parameters->format >= AV_SAMPLE_FMT_NB)
    {
        return std::nullopt;
    }

    const char *name = av_get_sample_fmt_name(
        static_cast<AVSampleFormat>(parameters->format));
    return name != nullptr ? usableText(name) : std::nullopt;
}

std::optional<ImageOrientation> streamOrientation(const AVStream *stream)
{
    if (stream == nullptr)
    {
        return std::nullopt;
    }

    if (stream->metadata != nullptr)
    {
        if (const AVDictionaryEntry *entry =
                av_dict_get(stream->metadata, "rotate", nullptr, 0);
            entry != nullptr && entry->value != nullptr)
        {
            const std::optional<std::int64_t> degrees =
                detail::parseSigned(detail::trimAscii(entry->value));

            if (degrees.has_value())
            {
                if (const std::optional<ImageOrientation> orientation =
                        detail::orientationForClockwiseRotation(*degrees);
                    orientation.has_value())
                {
                    return orientation;
                }
            }
        }
    }

    // Display matrix rotation is reported counter-clockwise by FFmpeg, so
    // negate it to obtain Keymist's clockwise orientation.
    const int32_t *matrix = nullptr;
    std::size_t matrixSize = 0;

#if LIBAVFORMAT_VERSION_MAJOR >= 62
    if (stream->codecpar != nullptr &&
        stream->codecpar->coded_side_data != nullptr &&
        stream->codecpar->nb_coded_side_data > 0)
    {
        const AVPacketSideData *sideData = av_packet_side_data_get(
            stream->codecpar->coded_side_data,
            stream->codecpar->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX);

        if (sideData != nullptr && sideData->data != nullptr)
        {
            matrix = reinterpret_cast<const int32_t *>(sideData->data);
            matrixSize = sideData->size;
        }
    }
#else
    {
        std::size_t size = 0;
        uint8_t *sideData =
            av_stream_get_side_data(stream, AV_PKT_DATA_DISPLAYMATRIX, &size);
        if (sideData != nullptr)
        {
            matrix = reinterpret_cast<const int32_t *>(sideData);
            matrixSize = size;
        }
    }
#endif

    if (matrix != nullptr && matrixSize >= 9u * sizeof(int32_t))
    {
        int32_t local[9] = {};
        std::memcpy(local, matrix, sizeof(local));
        const double rotation = av_display_rotation_get(local);

        if (std::isfinite(rotation))
        {
            return detail::orientationForClockwiseRotation(
                static_cast<std::int64_t>(std::llround(-rotation)));
        }
    }

    return std::nullopt;
}

Result<std::optional<CodecInfo>, ProbeFailure>
codecFromParameters(const AVCodecParameters *parameters,
                    const std::filesystem::path &path,
                    std::uint32_t streamIndex,
                    std::vector<ProbeWarning> &warnings, bool &missing)
{
    missing = false;

    if (parameters == nullptr || parameters->codec_id == AV_CODEC_ID_NONE)
    {
        missing = true;
        return Result<std::optional<CodecInfo>, ProbeFailure>::success(
            std::nullopt);
    }

    const AVCodecDescriptor *descriptor =
        avcodec_descriptor_get(parameters->codec_id);
    std::string identifier;

    if (descriptor != nullptr && descriptor->name != nullptr)
    {
        identifier = descriptor->name;
    }
    else
    {
        const char *name = avcodec_get_name(parameters->codec_id);
        if (name != nullptr)
        {
            identifier = name;
        }
    }

    if (!isUsableText(identifier) || identifier == "none")
    {
        missing = true;
        return Result<std::optional<CodecInfo>, ProbeFailure>::success(
            std::nullopt);
    }

    std::string displayName = identifier;

    if (descriptor != nullptr && descriptor->long_name != nullptr)
    {
        if (const std::optional<std::string> longName =
                usableText(descriptor->long_name);
            longName.has_value())
        {
            displayName = *longName;
        }
    }

    const auto codec = CodecInfo::create(identifier, displayName);

    if (!codec)
    {
        detail::addProbeWarning(warnings, ProbeWarningCode::InvalidField,
                                "codec identity was rejected", streamIndex);
        return Result<std::optional<CodecInfo>, ProbeFailure>::success(
            std::nullopt);
    }

    (void)path;
    return Result<std::optional<CodecInfo>, ProbeFailure>::success(
        std::optional<CodecInfo>(codec.value()));
}

void applyStreamTags(const AVStream *stream, MediaStream &result,
                     std::vector<ProbeWarning> &warnings)
{
    if (stream == nullptr || stream->metadata == nullptr)
    {
        return;
    }

    const auto applyTag = [&](const char *key, std::optional<std::string> &target,
                              const char *warningText) {
        const AVDictionaryEntry *entry =
            av_dict_get(stream->metadata, key, nullptr, 0);
        if (entry == nullptr || entry->value == nullptr)
        {
            return;
        }

        if (const std::optional<std::string> value =
                usableText(entry->value);
            value.has_value())
        {
            target = value;
        }
        else
        {
            detail::addProbeWarning(warnings, ProbeWarningCode::InvalidField,
                                    warningText,
                                    static_cast<std::uint32_t>(result.index));
        }
    };

    applyTag("language", result.language, "stream language was rejected");
    applyTag("title", result.title, "stream title was rejected");
}

struct StreamNormalization
{
    MediaStream stream;
    detail::ProbeStreamExtras extras;
};

Result<StreamNormalization, ProbeFailure>
normalizeNativeStream(const AVStream *nativeStream, std::uint32_t index,
                      const std::filesystem::path &path,
                      std::vector<ProbeWarning> &warnings)
{
    StreamNormalization result;
    result.stream.index = index;
    result.stream.status = MetadataStatus::Detected;

    if (nativeStream == nullptr || nativeStream->codecpar == nullptr)
    {
        return Result<StreamNormalization, ProbeFailure>::failure(
            makeProbeFailure(ProbeFailureKind::InvalidOutput, path,
                             "Stream metadata is unavailable",
                             "FFmpeg returned a stream without codec "
                             "parameters",
                             index));
    }

    const AVCodecParameters *parameters = nativeStream->codecpar;

    switch (parameters->codec_type)
    {
    case AVMEDIA_TYPE_VIDEO:
        result.stream.type = StreamType::Video;
        break;
    case AVMEDIA_TYPE_AUDIO:
        result.stream.type = StreamType::Audio;
        break;
    case AVMEDIA_TYPE_SUBTITLE:
        result.stream.type = StreamType::Subtitle;
        break;
    case AVMEDIA_TYPE_DATA:
    case AVMEDIA_TYPE_ATTACHMENT:
        result.stream.type = StreamType::Data;
        break;
    default:
        result.stream.type = StreamType::Unknown;
        result.stream.status = MetadataStatus::Partial;
        detail::addProbeWarning(
            warnings, ProbeWarningCode::UnknownStreamType,
            "stream codec_type is missing or unknown; the stream is "
            "represented as Unknown",
            index);
        break;
    }

    bool codecMissing = false;
    const auto codec = codecFromParameters(parameters, path, index, warnings,
                                           codecMissing);

    if (!codec)
    {
        return Result<StreamNormalization, ProbeFailure>::failure(
            codec.error());
    }

    if (codec.value().has_value())
    {
        result.stream.codec = *codec.value();
    }
    else if (codecMissing)
    {
        result.stream.status = MetadataStatus::Partial;
    }

    applyStreamTags(nativeStream, result.stream, warnings);

    bool durationInexact = false;
    result.stream.duration = streamDuration(nativeStream, durationInexact);

    if (durationInexact)
    {
        detail::addProbeWarning(
            warnings, ProbeWarningCode::InexactTime,
            "stream duration was rounded to the nearest 1/240000 second tick",
            index);
    }

    if (parameters->bit_rate > 0)
    {
        result.stream.bitrateBitsPerSecond =
            static_cast<std::uint64_t>(parameters->bit_rate);
    }

    result.extras.attachedPicture =
        (nativeStream->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0;

    switch (result.stream.type)
    {
    case StreamType::Video:
    {
        VideoStreamMetadata video;

        if (parameters->width > 0 && parameters->height > 0)
        {
            const auto resolution = core::video::VideoResolution::fromDimensions(
                parameters->width, parameters->height);

            if (resolution)
            {
                video.resolution = resolution.value();
            }
        }

        video.nominalFrameRate =
            frameRateFromRational(nativeStream->r_frame_rate);
        video.averageFrameRate =
            frameRateFromRational(nativeStream->avg_frame_rate);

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

        video.timebase = timebaseFromRational(nativeStream->time_base);
        video.scan = scanFromFieldOrder(parameters->field_order);

        if (nativeStream->sample_aspect_ratio.num > 0 &&
            nativeStream->sample_aspect_ratio.den > 0)
        {
            video.pixelAspectRatio = pixelAspectRatioFromRational(
                nativeStream->sample_aspect_ratio);
        }
        else
        {
            video.pixelAspectRatio = pixelAspectRatioFromRational(
                parameters->sample_aspect_ratio);
        }

        video.color = colorFromCodecParameters(parameters);
        video.bitDepth = bitDepthFromCodecParameters(parameters);
        video.pixelFormat = pixelFormatName(parameters);
        video.bitrateBitsPerSecond = result.stream.bitrateBitsPerSecond;
        video.duration = result.stream.duration;
        video.timestampRange =
            streamTimeRange(nativeStream, result.stream.duration);

        if (!video.resolution.has_value() ||
            (!video.nominalFrameRate.has_value() &&
             !video.averageFrameRate.has_value()) ||
            !video.timebase.has_value() || !result.stream.codec.has_value())
        {
            result.stream.status = MetadataStatus::Partial;
        }

        if (!video.isValid())
        {
            return Result<StreamNormalization, ProbeFailure>::failure(
                makeProbeFailure(
                    ProbeFailureKind::InvalidOutput, path,
                    "Video stream metadata is invalid",
                    "the FFmpeg video stream failed Keymist's invariants",
                    index));
        }

        result.stream.video = std::move(video);

        if (nativeStream->nb_frames > 0)
        {
            result.extras.frameCount =
                static_cast<std::uint64_t>(nativeStream->nb_frames);
        }
        result.extras.orientation =
            streamOrientation(nativeStream).value_or(ImageOrientation::Unknown);
        break;
    }
    case StreamType::Audio:
    {
        AudioStreamMetadata audio;

        if (parameters->sample_rate > 0)
        {
            const auto sampleRate =
                SampleRate::fromHertz(parameters->sample_rate);

            if (sampleRate)
            {
                audio.sampleRate = sampleRate.value();
            }
        }

        std::optional<std::uint16_t> channels;

        if (parameters->ch_layout.nb_channels > 0 &&
            parameters->ch_layout.nb_channels <=
                std::numeric_limits<std::uint16_t>::max())
        {
            channels = static_cast<std::uint16_t>(
                parameters->ch_layout.nb_channels);
            audio.channelCount = channels;
        }

        std::string layoutText;

        if (parameters->ch_layout.nb_channels > 0)
        {
            char layoutBuffer[128] = {};
            const int described = av_channel_layout_describe(
                &parameters->ch_layout, layoutBuffer, sizeof(layoutBuffer));

            if (described >= 0)
            {
                layoutBuffer[sizeof(layoutBuffer) - 1] = '\0';
                layoutText = layoutBuffer;
            }
        }

        const detail::ChannelLayoutParse layout =
            detail::parseProbeChannelLayout(layoutText, channels);
        audio.channelLayout = layout.layout;

        if (layout.adjusted)
        {
            detail::addProbeWarning(
                warnings, ProbeWarningCode::UnsupportedValue,
                "channel layout did not match the reported channel count; it "
                "was represented as Custom",
                index);
        }

        audio.bitDepth = bitDepthFromCodecParameters(parameters);
        audio.sampleFormat = sampleFormatName(parameters);
        audio.bitrateBitsPerSecond = result.stream.bitrateBitsPerSecond;
        audio.duration = result.stream.duration;
        audio.timebase = timebaseFromRational(nativeStream->time_base);

        if (!audio.sampleRate.has_value() ||
            !audio.channelCount.has_value() || !result.stream.codec.has_value())
        {
            result.stream.status = MetadataStatus::Partial;
        }

        if (!audio.isValid())
        {
            return Result<StreamNormalization, ProbeFailure>::failure(
                makeProbeFailure(
                    ProbeFailureKind::InvalidOutput, path,
                    "Audio stream metadata is invalid",
                    "the FFmpeg audio stream failed Keymist's invariants",
                    index));
        }

        result.stream.audio = std::move(audio);
        break;
    }
    case StreamType::Subtitle:
    case StreamType::Data:
    case StreamType::Unknown:
        if (!result.stream.codec.has_value())
        {
            result.stream.status = MetadataStatus::Partial;
        }
        break;
    }

    if (!result.stream.isValid())
    {
        return Result<StreamNormalization, ProbeFailure>::failure(
            makeProbeFailure(ProbeFailureKind::InvalidOutput, path,
                             "Stream metadata is invalid",
                             "the FFmpeg stream failed Keymist's invariants",
                             index));
    }

    return Result<StreamNormalization, ProbeFailure>::success(
        std::move(result));
}

Result<ProbeBackendResponse, ProbeFailure>
probeWithFfmpeg(const ProbeBackendRequest &request,
                const ProbeCancellationToken &cancellation)
{
    const ffmpeg::RuntimeInfo runtime = ffmpeg::runtimeInfo();

    if (!runtime.available || !ffmpeg::ensureRuntimeInitialized())
    {
        return failureResult(
            ProbeFailureKind::BackendUnavailable, request.path,
            "FFmpeg backend is unavailable",
            runtime.status.empty()
                ? "the linked FFmpeg runtime is not usable"
                : runtime.status);
    }

    std::error_code fileError;
    const std::filesystem::path absolutePath =
        std::filesystem::absolute(request.path, fileError);

    if (fileError)
    {
        return failureResult(
            ProbeFailureKind::FileReadFailed, request.path,
            "Media path cannot be resolved",
            "the absolute path could not be formed: " +
                fileError.message());
    }

    ffmpeg::detail::resetLastErrorLog();

    const auto deadline = deadlineFor(request.timeout);
    InterruptState interruptState;
    interruptState.cancellation = &cancellation;
    interruptState.deadline = deadline;

    ffmpeg::detail::FormatContext formatContext =
        ffmpeg::detail::FormatContext::allocate();

    if (!formatContext)
    {
        return failureResult(
            ProbeFailureKind::ResourceExhausted, request.path,
            "FFmpeg could not allocate probe state",
            "avformat_alloc_context() returned null");
    }

    formatContext.get()->interrupt_callback.callback = &interruptCallback;
    formatContext.get()->interrupt_callback.opaque = &interruptState;

    ffmpeg::detail::Dictionary options;
    int optionResult =
        options.set("probesize", std::to_string(kProbeSizeBytes).c_str());

    if (optionResult >= 0)
    {
        optionResult = options.set(
            "analyzeduration", std::to_string(kAnalyzeDurationMicros).c_str());
    }

    if (optionResult < 0)
    {
        return failureResult(
            ProbeFailureKind::ResourceExhausted, request.path,
            "FFmpeg probe options could not be configured",
            ffmpeg::describeError(optionResult));
    }

    if (interruptState.shouldInterrupt())
    {
        return interruptionFailure(interruptState, cancellation, request.path,
                                   request.timeout);
    }

    const std::string url = detail::pathToUtf8(absolutePath);
    const int openResult = formatContext.open(url.c_str(), options.out());

    if (openResult < 0)
    {
        const std::string context = ffmpeg::detail::lastErrorLog();

        if (interruptionRequested(interruptState, cancellation, openResult))
        {
            return interruptionFailure(interruptState, cancellation,
                                       request.path, request.timeout);
        }

        return ffmpegFailure(openResult, request.path,
                             "The media could not be opened",
                             "avformat_open_input", context);
    }

    if (interruptState.shouldInterrupt())
    {
        return interruptionFailure(interruptState, cancellation, request.path,
                                   request.timeout);
    }

    AVFormatContext *const native = formatContext.get();

    if (native->nb_streams == 0)
    {
        return failureResult(
            ProbeFailureKind::NoStreams, request.path,
            "The media contains no streams",
            "FFmpeg opened the container but reported zero streams");
    }

    if (native->nb_streams > request.maxStreams)
    {
        return failureResult(
            ProbeFailureKind::ResourceExhausted, request.path,
            "Probe output exceeds the stream limit",
            std::to_string(native->nb_streams) +
                " streams were reported; " +
                std::to_string(request.maxStreams) + " are allowed");
    }

    const int findResult = avformat_find_stream_info(native, nullptr);

    if (findResult < 0)
    {
        const std::string context = ffmpeg::detail::lastErrorLog();

        if (interruptionRequested(interruptState, cancellation, findResult))
        {
            return interruptionFailure(interruptState, cancellation,
                                       request.path, request.timeout);
        }

        return ffmpegFailure(findResult, request.path,
                             "The media stream information could not be read",
                             "avformat_find_stream_info", context);
    }

    if (interruptState.shouldInterrupt())
    {
        return interruptionFailure(interruptState, cancellation, request.path,
                                   request.timeout);
    }

    if (native->nb_streams == 0)
    {
        return failureResult(
            ProbeFailureKind::NoStreams, request.path,
            "The media contains no streams",
            "FFmpeg reported zero streams after reading stream information");
    }

    if (native->nb_streams > request.maxStreams)
    {
        return failureResult(
            ProbeFailureKind::ResourceExhausted, request.path,
            "Probe output exceeds the stream limit",
            std::to_string(native->nb_streams) +
                " streams were reported; " +
                std::to_string(request.maxStreams) + " are allowed");
    }

    std::vector<ProbeWarning> warnings;
    std::vector<MediaStream> streams;
    std::vector<detail::ProbeStreamExtras> extras;
    std::vector<std::uint32_t> seenIndexes;
    streams.reserve(native->nb_streams);
    extras.reserve(native->nb_streams);
    seenIndexes.reserve(native->nb_streams);

    for (unsigned int arrayIndex = 0; arrayIndex < native->nb_streams;
         ++arrayIndex)
    {
        if (cancellation.isCancellationRequested())
        {
            return failureResult(
                ProbeFailureKind::Cancelled, request.path,
                "Probe operation was cancelled",
                "cancellation was requested while reading stream metadata");
        }

        const AVStream *stream = native->streams[arrayIndex];

        if (stream == nullptr)
        {
            detail::addProbeWarning(
                warnings, ProbeWarningCode::InvalidField,
                "a stream entry was missing and was ignored");
            continue;
        }

        if (stream->index < 0 ||
            stream->index > std::numeric_limits<std::int32_t>::max())
        {
            detail::addProbeWarning(
                warnings, ProbeWarningCode::MissingStreamIndex,
                "a stream without a valid source-local index was ignored");
            continue;
        }

        const auto index = static_cast<std::uint32_t>(stream->index);

        if (std::find(seenIndexes.begin(), seenIndexes.end(), index) !=
            seenIndexes.end())
        {
            detail::addProbeWarning(
                warnings, ProbeWarningCode::DuplicateStreamIndex,
                "a stream with a duplicate index was ignored", index);
            continue;
        }

        seenIndexes.push_back(index);

        auto normalized =
            normalizeNativeStream(stream, index, request.path, warnings);

        if (!normalized)
        {
            return Result<ProbeBackendResponse, ProbeFailure>::failure(
                normalized.error());
        }

        streams.push_back(std::move(normalized).value().stream);
        extras.push_back(std::move(normalized).value().extras);
    }

    if (streams.empty())
    {
        return failureResult(
            ProbeFailureKind::MissingMetadata, request.path,
            "No usable stream metadata was found",
            "every reported stream was missing required fields");
    }

    const AVInputFormat *inputFormat = native->iformat;
    const std::string formatIdentifier =
        inputFormat != nullptr && inputFormat->name != nullptr
            ? inputFormat->name
            : std::string();
    const std::string formatLongName =
        inputFormat != nullptr && inputFormat->long_name != nullptr
            ? inputFormat->long_name
            : std::string();

    std::optional<MediaFormat> format = detail::buildProbeFormat(
        formatIdentifier, formatLongName, request.path, warnings);

    bool containerDurationInexact = false;
    std::optional<TimeValue> duration =
        formatDuration(native, containerDurationInexact);

    if (duration.has_value() && containerDurationInexact)
    {
        detail::addProbeWarning(
            warnings, ProbeWarningCode::InexactTime,
            "container duration was rounded to the nearest 1/240000 second "
            "tick");
    }

    std::optional<std::uint64_t> formatSize;
    std::error_code sizeError;
    const std::uintmax_t size =
        std::filesystem::file_size(absolutePath, sizeError);

    if (!sizeError)
    {
        formatSize = static_cast<std::uint64_t>(size);
    }

    // The AVFormatContext is no longer needed once all values are copied into
    // Keymist types. Closing it before assembly releases the file handle early.
    formatContext.reset();

    ProbeNormalizationContext normalizationContext;
    normalizationContext.path = request.path;
    normalizationContext.depth = request.depth;
    normalizationContext.backendIdentifier = "ffmpeg";
    const std::string runtimeVersion =
        detail::sanitizeDiagnostic(runtime.version, 256);
    normalizationContext.backendVersion =
        runtimeVersion.empty() ? std::string("unknown") : runtimeVersion;
    normalizationContext.maxStreams = request.maxStreams;

    detail::ProbeAssemblyInput assembly;
    assembly.format = std::move(format);
    assembly.formatName = formatIdentifier;
    assembly.duration = duration;
    assembly.formatSize = formatSize;
    assembly.streams = std::move(streams);
    assembly.extras = std::move(extras);
    assembly.warnings = std::move(warnings);
    assembly.context = std::move(normalizationContext);

    auto media = detail::assembleProbedMedia(std::move(assembly));

    if (!media)
    {
        return Result<ProbeBackendResponse, ProbeFailure>::failure(
            media.error());
    }

    ProbeBackendResponse response;
    response.media = std::move(media).value();
    return Result<ProbeBackendResponse, ProbeFailure>::success(
        std::move(response));
}

} // namespace

std::string_view FfmpegBackend::identifier() const noexcept
{
    return "ffmpeg";
}

std::string FfmpegBackend::version()
{
    std::lock_guard<std::mutex> lock(versionMutex_);

    if (!versionResolved_)
    {
        version_ = resolveVersion();
        versionResolved_ = true;
    }

    return version_;
}

std::string FfmpegBackend::resolveVersion()
{
    const ffmpeg::RuntimeInfo info = ffmpeg::runtimeInfo();

    if (!info.available)
    {
        return "unavailable";
    }

    const std::string cleaned =
        detail::sanitizeDiagnostic(info.version, 256);
    return cleaned.empty() ? "unknown" : cleaned;
}

core::errors::Result<ProbeBackendResponse, ProbeFailure>
FfmpegBackend::probe(const ProbeBackendRequest &request,
                     const ProbeCancellationToken &cancellation)
{
    if (request.path.empty())
    {
        return failureResult(ProbeFailureKind::InvalidRequest, request.path,
                             "Invalid probe request", "the path is empty");
    }

    if (request.timeout.count() <= 0)
    {
        return failureResult(ProbeFailureKind::InvalidRequest, request.path,
                             "Invalid probe request",
                             "the timeout must be greater than zero");
    }

    if (request.maxStreams == 0)
    {
        return failureResult(ProbeFailureKind::InvalidRequest, request.path,
                             "Invalid probe request",
                             "the stream limit must be greater than zero");
    }

    if (cancellation.isCancellationRequested())
    {
        return failureResult(
            ProbeFailureKind::Cancelled, request.path,
            "Probe operation was cancelled",
            "cancellation was requested before FFmpeg was opened");
    }

    std::error_code statusError;
    const std::filesystem::file_status fileStatus =
        std::filesystem::status(request.path, statusError);

    if (statusError)
    {
        return failureResult(
            statusError == std::errc::no_such_file_or_directory ||
                    statusError == std::errc::not_a_directory
                ? ProbeFailureKind::FileNotFound
                : statusError == std::errc::permission_denied
                      ? ProbeFailureKind::AccessDenied
                      : ProbeFailureKind::FileReadFailed,
            request.path, "Media file cannot be inspected",
            statusError.message());
    }

    if (!std::filesystem::exists(fileStatus))
    {
        return failureResult(ProbeFailureKind::FileNotFound, request.path,
                             "Media file was not found",
                             "the path does not exist");
    }

    if (!std::filesystem::is_regular_file(fileStatus))
    {
        return failureResult(ProbeFailureKind::InvalidRequest, request.path,
                             "Media path is not a regular file",
                             "directories and special files cannot be probed");
    }

    return probeWithFfmpeg(request, cancellation);
}

} // namespace keymist::media::probe

#else // KEYMIST_HAS_FFMPEG

namespace keymist::media::probe
{

std::string_view FfmpegBackend::identifier() const noexcept
{
    return "ffmpeg";
}

std::string FfmpegBackend::version()
{
    std::lock_guard<std::mutex> lock(versionMutex_);

    if (!versionResolved_)
    {
        version_ = "unavailable";
        versionResolved_ = true;
    }

    return version_;
}

core::errors::Result<ProbeBackendResponse, ProbeFailure>
FfmpegBackend::probe(const ProbeBackendRequest &request,
                     const ProbeCancellationToken &cancellation)
{
    (void)cancellation;
    return core::errors::Result<ProbeBackendResponse, ProbeFailure>::failure(
        makeProbeFailure(
            ProbeFailureKind::BackendUnavailable, request.path,
            "FFmpeg backend is unavailable",
            "Keymist was configured with KEYMIST_ENABLE_FFMPEG=OFF"));
}

} // namespace keymist::media::probe

#endif // KEYMIST_HAS_FFMPEG
