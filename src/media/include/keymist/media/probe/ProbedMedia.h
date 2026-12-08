#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/media/ImageMetadata.h"
#include "keymist/media/MediaFormat.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/MediaSource.h"
#include "keymist/media/MediaStream.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/media/probe/ProbeError.h"
#include "keymist/media/probe/ProbeOptions.h"

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace keymist::media::probe
{

// Which backend and depth produced a value, and when. Provenance is stored with
// the probe result, not inside MediaSource, because the media model describes
// technical facts rather than the tool that observed them.
struct ProbeProvenance
{
    std::string backendIdentifier;
    std::string backendVersion;
    ProbeDepth depth = ProbeDepth::Basic;
    std::chrono::system_clock::time_point probedAt{};

    friend bool operator==(const ProbeProvenance &lhs,
                           const ProbeProvenance &rhs) = default;
};

// A validated, normalized probe result. It is values-only and can be applied to
// a MediaSource through toMediaSourceUpdate() or applyToMediaSource(). A probe
// never creates project assets, mutates a MediaCatalog, checks availability
// beyond the file access needed to probe, or decodes media.
struct ProbedMedia
{
    MediaCategory category = MediaCategory::Unknown;
    std::optional<MediaFormat> format;
    std::optional<core::types::TimeValue> duration;
    std::optional<ImageMetadata> image;
    std::vector<MediaStream> streams;
    MediaFileIdentity fileIdentity;
    MetadataStatus status = MetadataStatus::Unknown;
    std::vector<ProbeWarning> warnings;
    ProbeProvenance provenance;

    [[nodiscard]] bool hasWarnings() const noexcept
    {
        return !warnings.empty();
    }

    [[nodiscard]] std::size_t streamCount() const noexcept
    {
        return streams.size();
    }

    [[nodiscard]] std::size_t streamCount(StreamType type) const noexcept;

    [[nodiscard]] bool hasStreamType(StreamType type) const noexcept
    {
        return streamCount(type) > 0;
    }

    [[nodiscard]] bool hasVideoStream() const noexcept
    {
        return hasStreamType(StreamType::Video);
    }

    [[nodiscard]] bool hasAudioStream() const noexcept
    {
        return hasStreamType(StreamType::Audio);
    }
};

// Converts a successful result into the partial update understood by
// MediaSource::withUpdate(). All detected fields are provided; no field is ever
// cleared by a probe.
[[nodiscard]] MediaSourceUpdate
toMediaSourceUpdate(const ProbedMedia &media);

// Applies a successful result to an existing source without changing identity,
// original filename, source type, or paths. The returned source is validated by
// MediaSource::withUpdate().
[[nodiscard]] core::errors::Result<MediaSource>
applyToMediaSource(const MediaSource &source, const ProbedMedia &media);

} // namespace keymist::media::probe
