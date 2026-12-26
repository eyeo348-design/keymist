#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/media/probe/ProbeCancellation.h"
#include "keymist/media/probe/ProbeError.h"
#include "keymist/media/probe/ProbeOptions.h"
#include "keymist/media/probe/ProbedMedia.h"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace keymist::media::probe
{

struct ProbeBackendRequest
{
    std::filesystem::path path;
    ProbeDepth depth = ProbeDepth::Basic;
    std::chrono::milliseconds timeout{5000};
    std::size_t maxOutputBytes = 8u * 1024u * 1024u;
    std::size_t maxStreams = 256;
};

struct ProbeBackendResponse
{
    // Backend-native output. For the ffprobe adapter this is JSON. The service
    // never evaluates backend text; it only parses and normalizes it.
    std::string payload;

    // Optional pre-normalized result for in-process backends. When present the
    // service uses it directly, replaces the trusted file identity and
    // provenance fields with its own observations, and still enforces the
    // configured stream limit. Backends that return this field must produce a
    // valid ProbedMedia value normalized through the shared assembly rules.
    std::optional<ProbedMedia> media;
};

// The boundary between the probe service and a concrete inspection tool. A
// backend is synchronous because the service owns worker threads, bounded
// concurrency, batching, progress, caching, and task lifetime. Implementations
// must be safe to call from several worker threads at once and must observe the
// cancellation token and timeout as promptly as their medium allows.
//
// A backend reports tool-level failures as structured ProbeFailure values. It
// does not create MediaSource values and does not touch the project model.
class ProbeBackend
{
public:
    virtual ~ProbeBackend() = default;

    // Stable identifier such as "ffprobe". Used only for diagnostics, cache
    // identity, and provenance.
    [[nodiscard]] virtual std::string_view identifier() const noexcept = 0;

    // Backend version used for cache invalidation and provenance. It may query
    // the tool on first use and return "unknown" when unavailable.
    [[nodiscard]] virtual std::string version() = 0;

    [[nodiscard]] virtual core::errors::Result<ProbeBackendResponse,
                                              ProbeFailure>
    probe(const ProbeBackendRequest &request,
          const ProbeCancellationToken &cancellation) = 0;
};

} // namespace keymist::media::probe
