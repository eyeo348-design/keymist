#pragma once

// Adaptation of the existing native FFmpeg backend to the MediaBackend
// contract. probe() delegates to the wrapped FfmpegBackend; no new probing
// logic is added. This header and its implementation contain no FFmpeg types.

#include "keymist/media/backend/MediaBackend.h"
#include "keymist/media/probe/FfmpegBackend.h"

#include <memory>

namespace keymist::media::backend
{

class FfmpegMediaBackend final : public MediaBackend
{
public:
    FfmpegMediaBackend();
    ~FfmpegMediaBackend() override;

    FfmpegMediaBackend(const FfmpegMediaBackend &) = delete;
    FfmpegMediaBackend &operator=(const FfmpegMediaBackend &) = delete;
    FfmpegMediaBackend(FfmpegMediaBackend &&) = delete;
    FfmpegMediaBackend &operator=(FfmpegMediaBackend &&) = delete;

    [[nodiscard]] std::string_view identifier() const noexcept override;
    [[nodiscard]] std::string_view displayName() const noexcept override;
    [[nodiscard]] std::string version() override;
    [[nodiscard]] BackendAvailability availability() const noexcept override;
    [[nodiscard]] MediaBackendCapabilities
    capabilities() const noexcept override;

    [[nodiscard]] core::errors::Result<ProbeBackendResponse, ProbeFailure>
    probe(const ProbeBackendRequest &request,
          const ProbeCancellationToken &cancellation) override;

    [[nodiscard]] ProbeBackend &probeBackend() noexcept override;

private:
    std::unique_ptr<media::probe::FfmpegBackend> backend_;
};

} // namespace keymist::media::backend
