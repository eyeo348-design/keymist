#pragma once

#include "keymist/media/probe/ProbeBackend.h"

#include <mutex>
#include <string>
#include <string_view>

namespace keymist::media::probe
{

// An in-process probe backend that reads container and stream metadata through
// the linked FFmpeg libraries (libavformat, libavcodec, libavutil).
//
// Design notes:
// - The public header intentionally exposes no FFmpeg types.
// - The backend reads headers and FFmpeg's bounded stream-info pass only. It
//   does not decode, read every packet, render, play, or export media.
// - ProbeBackend::probe is synchronous and thread-safe: each call owns its own
//   AVFormatContext and never shares mutable FFmpeg state between workers.
// - Cancellation and the request timeout are wired through FFmpeg's interrupt
//   callback so a stalled probe returns promptly without detaching threads.
// - When Keymist is built with KEYMIST_ENABLE_FFMPEG=OFF this backend still
//   exists and fails with ProbeFailureKind::BackendUnavailable.
class FfmpegBackend final : public ProbeBackend
{
public:
    FfmpegBackend() = default;

    [[nodiscard]] std::string_view identifier() const noexcept override;

    [[nodiscard]] std::string version() override;

    [[nodiscard]] core::errors::Result<ProbeBackendResponse, ProbeFailure>
    probe(const ProbeBackendRequest &request,
          const ProbeCancellationToken &cancellation) override;

private:
    [[nodiscard]] std::string resolveVersion();

    std::mutex versionMutex_;
    std::string version_;
    bool versionResolved_ = false;
};

} // namespace keymist::media::probe
