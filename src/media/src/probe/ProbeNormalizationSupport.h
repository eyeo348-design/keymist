#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/media/ImageMetadata.h"
#include "keymist/media/MediaFormat.h"
#include "keymist/media/MediaStream.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/media/probe/ProbeError.h"
#include "keymist/media/probe/ProbeNormalizer.h"
#include "keymist/media/probe/ProbedMedia.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace keymist::media::probe::detail
{

// Shared observation recorded while normalizing a single stream. The ffprobe
// JSON normalizer and the in-process FFmpeg backend both produce these extras
// so final category, image, status, provenance, and warning logic lives in one
// place.
struct ProbeStreamExtras
{
    std::optional<std::uint64_t> frameCount;
    ImageOrientation orientation = ImageOrientation::Unknown;
    bool attachedPicture = false;
};

struct ProbeAssemblyInput
{
    std::optional<MediaFormat> format;
    std::string formatName;
    std::optional<core::types::TimeValue> duration;
    std::optional<std::uint64_t> formatSize;
    std::vector<MediaStream> streams;
    std::vector<ProbeStreamExtras> extras;
    std::vector<ProbeWarning> warnings;
    ProbeNormalizationContext context;
};

// Adds a warning while enforcing the shared per-result cap.
void addProbeWarning(std::vector<ProbeWarning> &warnings,
                     ProbeWarningCode code, std::string message,
                     std::optional<std::uint32_t> streamIndex = std::nullopt);

struct ChannelLayoutParse
{
    ChannelLayout layout = ChannelLayout::Unknown;
    bool adjusted = false;
};

ChannelLayoutParse parseProbeChannelLayout(std::string_view text,
                                           std::optional<std::uint16_t> channels);

ImageAlpha imageAlphaForPixelFormat(std::string_view pixelFormat);
bool isImageExtension(std::string_view extension);
bool isImageFormatName(std::string_view formatName);

std::optional<ImageOrientation>
orientationForClockwiseRotation(std::int64_t degrees);

// Builds a validated MediaFormat from container identifiers and the probed
// path's extension. Missing identifiers and rejected values add warnings.
std::optional<MediaFormat>
buildProbeFormat(std::string_view identifier, std::string_view longName,
                 const std::filesystem::path &path,
                 std::vector<ProbeWarning> &warnings);

// Single normalization tail shared by all probe backends: duration fallback,
// stream category/asset classification, image metadata, warnings-driven status,
// and provenance assembly.
core::errors::Result<ProbedMedia, ProbeFailure>
assembleProbedMedia(ProbeAssemblyInput input);

} // namespace keymist::media::probe::detail
