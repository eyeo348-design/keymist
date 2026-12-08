#include "keymist/media/probe/FfprobeBackend.h"

#include "ProcessRunner.h"
#include "ProbeSupport.h"

#include <algorithm>
#include <utility>

namespace keymist::media::probe
{

namespace
{

std::string classifyNonZeroExit(const detail::ProcessOutcome &outcome)
{
    const std::string diagnostic = detail::sanitizeDiagnostic(
        outcome.standardError.empty() ? outcome.standardOutput
                                      : outcome.standardError);

    return diagnostic.empty()
               ? "exit code " + std::to_string(outcome.exitCode)
               : diagnostic;
}

ProbeFailureKind classifyFailure(const detail::ProcessOutcome &outcome)
{
    const std::string text =
        detail::lowerAscii(outcome.standardError + " " + outcome.standardOutput);

    if (outcome.abnormalTermination)
    {
        return ProbeFailureKind::BackendCrashed;
    }

    if (outcome.exitCode == 127 &&
        text.find("cannot execute") != std::string::npos)
    {
        return ProbeFailureKind::BackendUnavailable;
    }

    if (text.find("no such file or directory") != std::string::npos ||
        text.find("could not open") != std::string::npos)
    {
        return ProbeFailureKind::FileNotFound;
    }

    if (text.find("permission denied") != std::string::npos ||
        text.find("access is denied") != std::string::npos)
    {
        return ProbeFailureKind::AccessDenied;
    }

    if (text.find("invalid data found") != std::string::npos ||
        text.find("moov atom not found") != std::string::npos ||
        text.find("could not find codec parameters") != std::string::npos ||
        text.find("error while decoding") != std::string::npos ||
        text.find("malformed") != std::string::npos)
    {
        return ProbeFailureKind::CorruptMedia;
    }

    if (text.find("truncated") != std::string::npos ||
        text.find("partial file") != std::string::npos ||
        text.find("partial data") != std::string::npos)
    {
        return ProbeFailureKind::TruncatedMedia;
    }

    if (text.find("does not contain any stream") != std::string::npos ||
        text.find("output file is empty") != std::string::npos ||
        text.find("no streams") != std::string::npos)
    {
        return ProbeFailureKind::NoStreams;
    }

    if (text.find("unknown decoder") != std::string::npos ||
        text.find("decoder not found") != std::string::npos ||
        text.find("unsupported codec") != std::string::npos ||
        text.find("unsupported format") != std::string::npos)
    {
        return ProbeFailureKind::UnsupportedFormat;
    }

    return ProbeFailureKind::BackendFailure;
}

} // namespace

FfprobeBackend::FfprobeBackend(FfprobeBackendConfig config)
    : config_(std::move(config))
{
}

std::string_view FfprobeBackend::identifier() const noexcept
{
    return "ffprobe";
}

std::string FfprobeBackend::version()
{
    std::lock_guard<std::mutex> lock(versionMutex_);

    if (!versionResolved_)
    {
        version_ = resolveVersion();
        versionResolved_ = true;
    }

    return version_;
}

std::string FfprobeBackend::resolveVersion()
{
    if (!config_.versionOverride.empty())
    {
        return detail::sanitizeDiagnostic(config_.versionOverride, 256);
    }

    detail::ProcessRequest request;
    request.sourcePath = config_.executable;
    request.executable = config_.executable;
    request.arguments = {"-version"};
    request.timeout = config_.versionTimeout;
    request.maxOutputBytes = config_.maxVersionOutputBytes;

    const ProbeCancellationToken cancellation;
    const auto result = detail::runProcess(request, cancellation);

    if (!result)
    {
        return "unknown";
    }

    const std::string output = result.value().standardOutput;
    const std::size_t lineEnd = output.find('\n');
    std::string firstLine =
        lineEnd == std::string::npos ? output : output.substr(0, lineEnd);
    firstLine = detail::sanitizeDiagnostic(firstLine, 256);

    return firstLine.empty() ? "unknown" : firstLine;
}

core::errors::Result<ProbeBackendResponse, ProbeFailure>
FfprobeBackend::probe(const ProbeBackendRequest &request,
                      const ProbeCancellationToken &cancellation)
{
    if (request.path.empty())
    {
        return core::errors::Result<ProbeBackendResponse, ProbeFailure>::failure(
            makeProbeFailure(ProbeFailureKind::InvalidRequest, request.path,
                             "Invalid probe request", "the path is empty"));
    }

    detail::ProcessRequest process;
    process.sourcePath = request.path;
    process.executable = config_.executable;
    process.timeout = request.timeout;
    process.maxOutputBytes = request.maxOutputBytes;

    process.arguments = {
        "-hide_banner", "-v", "error", "-print_format", "json",
        "-show_format", "-show_streams", "-show_error"};

    if (request.depth == ProbeDepth::Extended)
    {
        process.arguments.push_back("-show_chapters");
        process.arguments.push_back("-show_programs");
    }

    process.arguments.push_back("-i");
    process.arguments.push_back(detail::pathToUtf8(request.path));

    const auto result = detail::runProcess(process, cancellation);

    if (!result)
    {
        return core::errors::Result<ProbeBackendResponse, ProbeFailure>::failure(
            result.error());
    }

    const detail::ProcessOutcome &outcome = result.value();

    if (outcome.exitCode != 0)
    {
        const ProbeFailureKind kind = classifyFailure(outcome);

        return core::errors::Result<ProbeBackendResponse, ProbeFailure>::failure(
            makeProbeFailure(kind, request.path,
                             "The probe backend could not inspect the media",
                             classifyNonZeroExit(outcome)));
    }

    if (outcome.standardOutput.empty())
    {
        return core::errors::Result<ProbeBackendResponse, ProbeFailure>::failure(
            makeProbeFailure(ProbeFailureKind::InvalidOutput, request.path,
                             "The probe backend returned no output",
                             "standard output was empty"));
    }

    ProbeBackendResponse response;
    response.payload = outcome.standardOutput;

    return core::errors::Result<ProbeBackendResponse, ProbeFailure>::success(
        std::move(response));
}

} // namespace keymist::media::probe
