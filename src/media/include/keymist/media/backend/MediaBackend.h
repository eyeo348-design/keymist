#pragma once

// The stable, backend-independent media backend contract.
//
// MediaBackend sits between Keymist media services and concrete backend
// implementations (for example ffprobe or the native FFmpeg backend). It is
// intentionally small: it reports who a backend is, what it can do, and probes
// media. Decoding, preview, playback, audio, and rendering are future extension
// points represented only by capability bits (see MediaBackendCapability); no
// operation contracts for them exist yet.
//
// No FFmpeg type and no Qt type appears in this header.

#include "keymist/core/errors/Result.h"
#include "keymist/media/backend/MediaBackendCapability.h"
#include "keymist/media/probe/ProbeBackend.h"
#include "keymist/media/probe/ProbeCancellation.h"

#include <memory>
#include <string>
#include <string_view>

namespace keymist::media::backend
{

using keymist::media::probe::ProbeBackend;
using keymist::media::probe::ProbeBackendRequest;
using keymist::media::probe::ProbeBackendResponse;
using keymist::media::probe::ProbeCancellationToken;
using keymist::media::probe::ProbeFailure;

// The boundary between Keymist media services and a concrete media backend.
//
// A backend is synchronous because the service owns worker threads, bounded
// concurrency, batching, progress, caching, and task lifetime. Implementations
// must be safe to call from several worker threads at once and must observe the
// cancellation token and timeout as promptly as their medium allows.
//
// Backend-specific implementation details (FFmpeg contexts, ffprobe process
// invocation, future decoder state) remain private to the backend's module.
class MediaBackend
{
public:
    virtual ~MediaBackend() = default;

    // Stable backend identifier such as "ffprobe" or "ffmpeg". Used for
    // diagnostics, cache identity, provenance, and registry selection.
    [[nodiscard]] virtual std::string_view identifier() const noexcept = 0;

    // Human-readable display name for UI and diagnostics.
    [[nodiscard]] virtual std::string_view displayName() const noexcept = 0;

    // Backend version. May query the underlying tool or library on first use
    // and return "unknown" when unavailable.
    [[nodiscard]] virtual std::string version() = 0;

    // Whether the backend as a whole can be used.
    [[nodiscard]] virtual BackendAvailability availability() const noexcept = 0;

    // Capabilities the backend actually implements. Future operations are
    // deliberately not set.
    [[nodiscard]] virtual MediaBackendCapabilities
    capabilities() const noexcept = 0;

    // Probe a media file for container and stream metadata. This is the same
    // probing operation as ProbeBackend::probe, exposed through the backend
    // abstraction. It does not decode frames or samples.
    [[nodiscard]] virtual core::errors::Result<ProbeBackendResponse, ProbeFailure>
    probe(const ProbeBackendRequest &request,
          const ProbeCancellationToken &cancellation) = 0;

    // Access the underlying probe backend, for example to hand it to
    // ProbeService. The MediaBackend retains ownership; the returned reference
    // is valid for the lifetime of this MediaBackend.
    virtual ProbeBackend &probeBackend() noexcept = 0;
};

} // namespace keymist::media::backend
