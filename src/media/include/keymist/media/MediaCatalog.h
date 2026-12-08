#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/media/MediaSource.h"

#include <filesystem>
#include <vector>

namespace keymist::media
{

// A collection of media sources with stable identities. It enforces unique
// source identities and never removes or rewrites a source because a file is
// missing. Reference counting is deliberately absent: the project layer decides
// which sources are in use.
class MediaCatalog final
{
public:
    MediaCatalog() = default;

    [[nodiscard]] const std::vector<MediaSource> &sources() const noexcept
    {
        return sources_;
    }

    [[nodiscard]] const MediaSource *
    findSource(const core::types::MediaSourceId &sourceId) const noexcept;
    [[nodiscard]] MediaSource *
    findSource(const core::types::MediaSourceId &sourceId) noexcept;

    [[nodiscard]] bool
    contains(const core::types::MediaSourceId &sourceId) const noexcept
    {
        return findSource(sourceId) != nullptr;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<void> addSource(MediaSource source);

    [[nodiscard]] core::errors::Result<void>
    removeSource(const core::types::MediaSourceId &sourceId);

    // Applies a relink to the source location. Identity and all detected
    // metadata are preserved; availability becomes Unverified.
    [[nodiscard]] core::errors::Result<void>
    relinkSource(const core::types::MediaSourceId &sourceId,
                 std::filesystem::path newPath);

    [[nodiscard]] core::errors::Result<void>
    setSourceAvailability(const core::types::MediaSourceId &sourceId,
                          MediaAvailability availability);

    [[nodiscard]] core::errors::Result<void>
    updateSource(const core::types::MediaSourceId &sourceId,
                 const MediaSourceUpdate &update);

    friend bool operator==(const MediaCatalog &lhs,
                           const MediaCatalog &rhs) = default;

private:
    std::vector<MediaSource> sources_;
};

} // namespace keymist::media
