#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/media/probe/ProbeCancellation.h"
#include "keymist/media/probe/ProbeError.h"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace keymist::media::probe::detail
{

struct ProcessRequest
{
    // Used only to attach a source path to a failure. Not passed to the child.
    std::filesystem::path sourcePath;

    std::filesystem::path executable;
    std::vector<std::string> arguments;
    std::chrono::milliseconds timeout{5000};
    std::size_t maxOutputBytes = 8u * 1024u * 1024u;
};

struct ProcessOutcome
{
    int exitCode = 0;
    bool timedOut = false;
    bool cancelled = false;
    bool truncated = false;
    bool abnormalTermination = false;
    std::string standardOutput;
    std::string standardError;
};

// Runs one child process without a shell. Arguments are passed separately.
// Standard output and error are bounded. On timeout or cancellation the child
// is terminated. Tool-level failures are returned as structured ProbeFailure
// values so the backend can add media-specific classification.
[[nodiscard]] core::errors::Result<ProcessOutcome, ProbeFailure>
runProcess(const ProcessRequest &request,
           const ProbeCancellationToken &cancellation);

} // namespace keymist::media::probe::detail
