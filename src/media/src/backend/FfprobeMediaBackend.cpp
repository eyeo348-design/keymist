#include "keymist/media/backend/FfprobeMediaBackend.h"

namespace keymist::media::backend
{

FfprobeMediaBackend::FfprobeMediaBackend(
    const media::probe::FfprobeBackendConfig &config)
    : backend_(std::make_unique<media::probe::FfprobeBackend>(config))
{
}

FfprobeMediaBackend::~FfprobeMediaBackend() = default;

std::string_view FfprobeMediaBackend::identifier() const noexcept
{
    return "ffprobe";
}

std::string_view FfprobeMediaBackend::displayName() const noexcept
{
    return "FFprobe";
}

std::string FfprobeMediaBackend::version()
{
    return backend_->version();
}

BackendAvailability FfprobeMediaBackend::availability() const noexcept
{
    return BackendAvailability::Available;
}

MediaBackendCapabilities FfprobeMediaBackend::capabilities() const noexcept
{
    MediaBackendCapabilities caps;
    caps |= MediaBackendCapability::Probing;
    caps |= MediaBackendCapability::ContainerInspection;
    caps |= MediaBackendCapability::VideoStreamInspection;
    caps |= MediaBackendCapability::AudioStreamInspection;
    caps |= MediaBackendCapability::SubtitleInspection;
    caps |= MediaBackendCapability::ImageInspection;
    return caps;
}

core::errors::Result<ProbeBackendResponse, ProbeFailure>
FfprobeMediaBackend::probe(const ProbeBackendRequest &request,
                           const ProbeCancellationToken &cancellation)
{
    return backend_->probe(request, cancellation);
}

ProbeBackend &FfprobeMediaBackend::probeBackend() noexcept
{
    return *backend_;
}

} // namespace keymist::media::backend
