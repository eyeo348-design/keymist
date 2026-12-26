#include "keymist/media/ffmpeg/FfmpegRuntime.h"

#ifdef KEYMIST_HAS_FFMPEG

#include "FfmpegRuntimeInternal.h"

#include "../probe/ProbeSupport.h"

#include "keymist/core/logging/Logger.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavcodec/version.h>
#include <libavformat/avformat.h>
#include <libavformat/version.h>
#include <libavutil/avutil.h>
#include <libavutil/error.h>
#include <libavutil/log.h>
#include <libavutil/version.h>
}

namespace keymist::media::ffmpeg
{

namespace
{

std::once_flag g_runtimeOnce;
std::atomic<bool> g_loggingInitialized{false};
std::mutex g_logRateMutex;
std::chrono::steady_clock::time_point g_logWindowStart{};
std::size_t g_logWindowCount = 0;
constexpr std::size_t kMaxLogsPerSecond = 20;

// Per-thread capture of the first error emitted while a probe runs. Each probe
// resets this before opening media and reads it after a failure, so concurrent
// probes never observe each other's diagnostics.
thread_local char g_lastErrorLog[512] = {};
thread_local bool g_hasLastErrorLog = false;

unsigned majorOf(unsigned version) noexcept
{
    return (version >> 16) & 0xffu;
}

unsigned minorOf(unsigned version) noexcept
{
    return (version >> 8) & 0xffu;
}

unsigned microOf(unsigned version) noexcept
{
    return version & 0xffu;
}

std::string formatVersion(unsigned version)
{
    return std::to_string(majorOf(version)) + "." +
           std::to_string(minorOf(version)) + "." +
           std::to_string(microOf(version));
}

std::string compileVersion(unsigned major, unsigned minor, unsigned micro)
{
    return std::to_string(major) + "." + std::to_string(minor) + "." +
           std::to_string(micro);
}

// Limits the amount of FFmpeg-originated log traffic across all threads. One
// malformed file may emit dozens of errors; Keymist keeps the actionable first
// few and drops the rest instead of flooding the log.
bool logBudgetAvailable() noexcept
{
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(g_logRateMutex);

    if (g_logWindowStart.time_since_epoch().count() == 0 ||
        now - g_logWindowStart >= std::chrono::seconds(1))
    {
        g_logWindowStart = now;
        g_logWindowCount = 0;
    }

    if (g_logWindowCount >= kMaxLogsPerSecond)
    {
        return false;
    }

    ++g_logWindowCount;
    return true;
}

void ffmpegLogCallback(void *avcl, int level, const char *format,
                       va_list arguments)
{
    // Only warnings and errors are forwarded. Quieter informational messages
    // are ignored before formatting so no work is done for them.
    if (level > AV_LOG_WARNING)
    {
        return;
    }

    if (format == nullptr)
    {
        return;
    }

    char buffer[768];
    int prefix = 1;
    const int written = av_log_format_line2(avcl, level, format, arguments,
                                            buffer, sizeof(buffer), &prefix);
    buffer[sizeof(buffer) - 1] = '\0';

    const std::size_t length =
        written > 0
            ? std::min<std::size_t>(static_cast<std::size_t>(written),
                                    sizeof(buffer) - 1)
            : std::char_traits<char>::length(buffer);
    const std::string text = probe::detail::sanitizeDiagnostic(
        std::string_view(buffer, length), 512);

    if (text.empty())
    {
        return;
    }

    if (level <= AV_LOG_ERROR && !g_hasLastErrorLog)
    {
        const std::size_t copyLength =
            std::min<std::size_t>(text.size(), sizeof(g_lastErrorLog) - 1);
        std::memcpy(g_lastErrorLog, text.data(), copyLength);
        g_lastErrorLog[copyLength] = '\0';
        g_hasLastErrorLog = true;
    }

    if (!logBudgetAvailable())
    {
        return;
    }

    if (level <= AV_LOG_ERROR)
    {
        KEYMIST_LOG_ERROR("FFmpeg: {}", text);
    }
    else
    {
        KEYMIST_LOG_WARN("FFmpeg: {}", text);
    }
}

void installLoggingBridge()
{
    // No deprecated av_register_all()/avcodec_register_all() calls: FFmpeg 6+
    // initializes codecs and demuxers lazily. The logging callback is the only
    // process-wide setup Keymist performs, and it runs exactly once.
    av_log_set_level(AV_LOG_WARNING);
    av_log_set_callback(&ffmpegLogCallback);
    g_loggingInitialized.store(true, std::memory_order_release);
}

bool runtimeVersionsMatchHeaders() noexcept
{
    return majorOf(avutil_version()) == LIBAVUTIL_VERSION_MAJOR &&
           majorOf(avcodec_version()) == LIBAVCODEC_VERSION_MAJOR &&
           majorOf(avformat_version()) == LIBAVFORMAT_VERSION_MAJOR;
}

LibraryInfo libraryInfo(const char *name, unsigned runtimeVersion,
                        unsigned compileMajor, unsigned compileMinor,
                        unsigned compileMicro)
{
    LibraryInfo info;
    info.name = name;
    info.version = formatVersion(runtimeVersion);
    info.compileTimeMajor = compileMajor;
    info.compileTimeMinor = compileMinor;
    info.compileTimeMicro = compileMicro;
    info.runtimeMajor = majorOf(runtimeVersion);
    info.runtimeMinor = minorOf(runtimeVersion);
    info.runtimeMicro = microOf(runtimeVersion);
    return info;
}

} // namespace

bool ensureRuntimeInitialized() noexcept
{
    std::call_once(g_runtimeOnce, installLoggingBridge);
    return runtimeVersionsMatchHeaders();
}

RuntimeInfo runtimeInfo()
{
    RuntimeInfo info;
    info.compiledIn = true;

    const bool compatible = ensureRuntimeInitialized();
    info.loggingInitialized =
        g_loggingInitialized.load(std::memory_order_acquire);
    info.available = compatible;
    info.availability =
        compatible ? Availability::Available : Availability::Unavailable;

    const char *version = av_version_info();
    info.version = version != nullptr ? version : "";

    const char *license = avutil_license();
    info.license = license != nullptr ? license : "";

    const char *configuration = avutil_configuration();
    info.configuration = configuration != nullptr ? configuration : "";

    info.libraries.push_back(libraryInfo(
        "libavutil", avutil_version(), LIBAVUTIL_VERSION_MAJOR,
        LIBAVUTIL_VERSION_MINOR, LIBAVUTIL_VERSION_MICRO));
    info.libraries.push_back(libraryInfo(
        "libavcodec", avcodec_version(), LIBAVCODEC_VERSION_MAJOR,
        LIBAVCODEC_VERSION_MINOR, LIBAVCODEC_VERSION_MICRO));
    info.libraries.push_back(libraryInfo(
        "libavformat", avformat_version(), LIBAVFORMAT_VERSION_MAJOR,
        LIBAVFORMAT_VERSION_MINOR, LIBAVFORMAT_VERSION_MICRO));

    info.status =
        compatible
            ? "FFmpeg libraries are available"
            : "FFmpeg runtime library major versions do not match the headers "
              "Keymist was compiled against";

    return info;
}

ErrorCategory classifyError(int ffmpegErrorCode) noexcept
{
    if (ffmpegErrorCode == 0)
    {
        return ErrorCategory::None;
    }

    if (ffmpegErrorCode == AVERROR(ENOENT) ||
        ffmpegErrorCode == AVERROR(ENOTDIR) ||
        ffmpegErrorCode == AVERROR(EACCES) ||
        ffmpegErrorCode == AVERROR(EPERM) ||
        ffmpegErrorCode == AVERROR(EBADF) ||
        ffmpegErrorCode == AVERROR(EISDIR) ||
        ffmpegErrorCode == AVERROR(EIO))
    {
        return ErrorCategory::FileAccess;
    }

    if (ffmpegErrorCode == AVERROR(EINVAL))
    {
        return ErrorCategory::InvalidMedia;
    }

    if (ffmpegErrorCode == AVERROR(ENOMEM) ||
        ffmpegErrorCode == AVERROR(EOVERFLOW) ||
        ffmpegErrorCode == AVERROR(EFBIG))
    {
        return ErrorCategory::ResourceExhausted;
    }

    if (ffmpegErrorCode == AVERROR_DEMUXER_NOT_FOUND ||
        ffmpegErrorCode == AVERROR(ENOSYS) ||
        ffmpegErrorCode == AVERROR(ENOTSUP) ||
        ffmpegErrorCode == AVERROR(EOPNOTSUPP))
    {
        return ErrorCategory::UnsupportedFormat;
    }

    if (ffmpegErrorCode == AVERROR_DECODER_NOT_FOUND)
    {
        return ErrorCategory::UnsupportedCodec;
    }

    if (ffmpegErrorCode == AVERROR_INVALIDDATA)
    {
        return ErrorCategory::CorruptMedia;
    }

    if (ffmpegErrorCode == AVERROR_EOF)
    {
        return ErrorCategory::EndOfFile;
    }

    if (ffmpegErrorCode == AVERROR_EXIT)
    {
        return ErrorCategory::Cancelled;
    }

    if (ffmpegErrorCode == AVERROR(ETIMEDOUT))
    {
        return ErrorCategory::Timeout;
    }

    if (ffmpegErrorCode == AVERROR_BUG ||
        ffmpegErrorCode == AVERROR_BUG2 ||
        ffmpegErrorCode == AVERROR_PATCHWELCOME ||
        ffmpegErrorCode == AVERROR_UNKNOWN)
    {
        return ErrorCategory::Internal;
    }

    return ErrorCategory::Unknown;
}

std::string describeError(int ffmpegErrorCode)
{
    if (ffmpegErrorCode == 0)
    {
        return "no error";
    }

    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    const int result =
        av_strerror(ffmpegErrorCode, buffer, sizeof(buffer));

    if (result < 0)
    {
        return "FFmpeg error " + std::to_string(ffmpegErrorCode);
    }

    buffer[sizeof(buffer) - 1] = '\0';
    return probe::detail::sanitizeDiagnostic(buffer, 512);
}

namespace detail
{

void resetLastErrorLog() noexcept
{
    g_lastErrorLog[0] = '\0';
    g_hasLastErrorLog = false;
}

std::string lastErrorLog()
{
    if (!g_hasLastErrorLog)
    {
        return {};
    }

    return std::string(g_lastErrorLog);
}

} // namespace detail

} // namespace keymist::media::ffmpeg

#else // KEYMIST_HAS_FFMPEG

namespace keymist::media::ffmpeg
{

bool ensureRuntimeInitialized() noexcept
{
    return false;
}

RuntimeInfo runtimeInfo()
{
    RuntimeInfo info;
    info.compiledIn = false;
    info.available = false;
    info.availability = Availability::Disabled;
    info.loggingInitialized = false;
    info.status =
        "FFmpeg support is disabled in this build (KEYMIST_ENABLE_FFMPEG=OFF)";
    return info;
}

ErrorCategory classifyError(int ffmpegErrorCode) noexcept
{
    if (ffmpegErrorCode == 0)
    {
        return ErrorCategory::None;
    }

    return ErrorCategory::MissingFfmpeg;
}

std::string describeError(int ffmpegErrorCode)
{
    if (ffmpegErrorCode == 0)
    {
        return "no error";
    }

    return "FFmpeg support is not compiled into this build (error code " +
           std::to_string(ffmpegErrorCode) + ")";
}

} // namespace keymist::media::ffmpeg

#endif // KEYMIST_HAS_FFMPEG
