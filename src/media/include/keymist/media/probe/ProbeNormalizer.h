#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/probe/ProbeError.h"
#include "keymist/media/probe/ProbeOptions.h"
#include "keymist/media/probe/ProbedMedia.h"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

namespace keymist::media::probe
{

// All non-JSON inputs needed to turn backend output into a Keymist value. The
// service supplies file identity and provenance; the normalizer never touches
// the filesystem, clock, project model, or catalog.
struct ProbeNormalizationContext
{
    std::filesystem::path path;
    MediaFileIdentity fileIdentity;
    ProbeDepth depth = ProbeDepth::Basic;
    std::string backendIdentifier;
    std::string backendVersion;
    std::size_t maxStreams = 256;
    std::size_t maxJsonDepth = 32;
    std::chrono::system_clock::time_point probedAt{};
};

// Parses the ffprobe JSON schema (format, streams, tags, side data) and
// normalizes it into validated Keymist domain values. Missing values remain
// absent; unknown or contradictory values are ignored with a warning unless
// they make the result structurally unusable, in which case a structured
// failure is returned.
[[nodiscard]] core::errors::Result<ProbedMedia, ProbeFailure>
normalizeFfprobeJson(std::string_view json,
                     const ProbeNormalizationContext &context);

} // namespace keymist::media::probe
