#include "keymist/media/backend/FfmpegMediaBackend.h"

namespace keymist::media::backend
{

FfmpegMediaBackend::FfmpegMediaBackend()
    : backend_(std::make_unique<media::probe::FfmpegBackend>())
{
}

FfmpegMediaBackend::~FfmpegMediaBackend() = default;

std::string_view FfmpegMediaBackend::identifier() const noexcept
{
    return "ffmpeg";
}

std::string_view FfmpegMediaBackend::displayName() const noexcept
{
    return "FFmpeg";
}

std::string FfmpegMediaBackend::version()
{
    return backend_->version();
}

BackendAvailability FfmpegMediaBackend::availability() const noexcept
{
    // The backend object is usable in both FFmpeg-enabled and FFmpeg-disabled
    // builds. In a disabled build probe() reports BackendUnavailable.
    return BackendAvailability::Available;
}

MediaBackendCapabilities FfmpegMediaBackend::capabilities() const noexcept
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
FfmpegMediaBackend::probe(const ProbeBackendRequest &request,
                          const ProbeCancellationToken &cancellation)
{
    return backend_->probe(request, cancellation);
}

ProbeBackend &FfmpegMediaBackend::probeBackend() noexcept
{
    return *backend_;
}

} // namespace keymist::media::backend
