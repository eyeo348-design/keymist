#pragma once

// Adaptation of the existing external ffprobe backend to the MediaBackend
// contract. probe() delegates to the wrapped FfprobeBackend; no new probing
// logic is added.

#include "keymist/media/backend/MediaBackend.h"
#include "keymist/media/probe/FfprobeBackend.h"

#include <memory>

namespace keymist::media::backend
{

class FfprobeMediaBackend final : public MediaBackend
{
public:
    explicit FfprobeMediaBackend(
        const media::probe::FfprobeBackendConfig &config = {});
    ~FfprobeMediaBackend() override;

    FfprobeMediaBackend(const FfprobeMediaBackend &) = delete;
    FfprobeMediaBackend &operator=(const FfprobeMediaBackend &) = delete;
    FfprobeMediaBackend(FfprobeMediaBackend &&) = delete;
    FfprobeMediaBackend &operator=(FfprobeMediaBackend &&) = delete;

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
    std::unique_ptr<media::probe::FfprobeBackend> backend_;
};

} // namespace keymist::media::backend
