#pragma once

#include "keymist/media/probe/ProbeBackend.h"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>

namespace keymist::media::probe
{

struct FfprobeBackendConfig
{
    // A bare name is resolved through PATH; an absolute path is used directly.
    // The executable is never invoked through a shell.
    std::filesystem::path executable = "ffprobe";

    // When non-empty, this value is reported as the backend version and no
    // version command is executed. Useful for packaged builds with a known
    // tool version.
    std::string versionOverride;

    std::chrono::milliseconds versionTimeout{2000};
    std::size_t maxVersionOutputBytes = 64u * 1024u;
};

// An external-process backend that runs ffprobe and returns its JSON output.
//
// Design notes:
// - ffprobe is a separate executable. Keymist does not link libavformat or any
//   FFmpeg library, so no FFmpeg code is distributed inside the Keymist binary.
// - Arguments are passed as separate values through the process API. No command
//   string is built for, or interpreted by, a shell.
// - Standard output is bounded and parsed strictly. Standard error is used only
//   to classify a failure, is bounded, and is never executed.
// - Basic probing reads headers only. Extended probing adds chapters and
//   programs. Neither mode decodes frames.
//
// The backend is thread-safe. The version query is performed lazily once.
class FfprobeBackend final : public ProbeBackend
{
public:
    explicit FfprobeBackend(FfprobeBackendConfig config = {});

    [[nodiscard]] std::string_view identifier() const noexcept override;

    [[nodiscard]] std::string version() override;

    [[nodiscard]] core::errors::Result<ProbeBackendResponse, ProbeFailure>
    probe(const ProbeBackendRequest &request,
          const ProbeCancellationToken &cancellation) override;

private:
    [[nodiscard]] std::string resolveVersion();

    FfprobeBackendConfig config_;
    std::mutex versionMutex_;
    std::string version_;
    bool versionResolved_ = false;
};

} // namespace keymist::media::probe
