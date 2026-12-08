#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/media/MediaTypes.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace keymist::media
{

// Where a source was found and where it is currently expected to be, together
// with an explicit availability state. Identity is the MediaSourceId, never a
// path. Relinking changes the current path without changing identity.
//
// This type never touches the filesystem. The caller or a future media service
// decides that a path exists and what availability it has.
class MediaLocation final
{
public:
    MediaLocation() = default;

    // Both paths must be non-empty and availability must be a known value.
    [[nodiscard]] static core::errors::Result<MediaLocation>
    create(std::filesystem::path originalPath,
           std::filesystem::path currentPath,
           MediaAvailability availability = MediaAvailability::Unknown);

    [[nodiscard]] const std::filesystem::path &originalPath() const noexcept
    {
        return originalPath_;
    }

    [[nodiscard]] const std::filesystem::path &currentPath() const noexcept
    {
        return currentPath_;
    }

    [[nodiscard]] MediaAvailability availability() const noexcept
    {
        return availability_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] bool isAvailable() const noexcept
    {
        return availability_ == MediaAvailability::Available;
    }

    [[nodiscard]] bool isMissing() const noexcept
    {
        return availability_ == MediaAvailability::Missing;
    }

    [[nodiscard]] bool requiresAttention() const noexcept
    {
        return requiresMediaAttention(availability_);
    }

    // Updates the current path and marks the source Unverified. The model does
    // not assume a replacement file exists or matches the original.
    [[nodiscard]] core::errors::Result<MediaLocation>
    relinked(std::filesystem::path newPath) const;

    [[nodiscard]] core::errors::Result<MediaLocation>
    withAvailability(MediaAvailability availability) const;

    friend bool operator==(const MediaLocation &lhs,
                           const MediaLocation &rhs) = default;

private:
    MediaLocation(std::filesystem::path originalPath,
                  std::filesystem::path currentPath,
                  MediaAvailability availability);

    std::filesystem::path originalPath_;
    std::filesystem::path currentPath_;
    MediaAvailability availability_ = MediaAvailability::Unknown;
};

// Lightweight hints for identifying an external file across imports. None of
// these values is a guaranteed unique identity and none of them replaces the
// stable MediaSourceId.
//
// A full-file cryptographic hash is deliberately not computed here. A
// fingerprint is optional, caller-supplied, and must be documented by the
// future analysis service that produces it.
struct MediaFileIdentity
{
    std::optional<std::uint64_t> sizeBytes;
    std::optional<WallClockTime> lastModified;
    std::optional<std::string> canonicalPath;
    std::optional<std::string> fingerprint;

    [[nodiscard]] bool hasAny() const noexcept
    {
        return sizeBytes.has_value() || lastModified.has_value() ||
               canonicalPath.has_value() || fingerprint.has_value();
    }

    [[nodiscard]] bool isValid() const noexcept
    {
        return (!canonicalPath.has_value() ||
                isValidMetadataText(*canonicalPath)) &&
               (!fingerprint.has_value() || isValidMetadataText(*fingerprint));
    }

    friend bool operator==(const MediaFileIdentity &lhs,
                           const MediaFileIdentity &rhs) = default;
};

} // namespace keymist::media
