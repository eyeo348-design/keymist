#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/project/ProjectTypes.h"

#include <string>

namespace keymist::project
{

// Construction data for a project media asset. The display name is project
// metadata and may differ from the source's original filename. The asset
// references technical media information through sourceId; it does not copy
// paths, duration, codecs, streams, or other source metadata.
struct MediaAssetInfo
{
    core::types::MediaSourceId sourceId{};
    std::string displayName;
    core::types::MediaBinId binId{};
    WallClockTime importedAt{};
};

// A project's logical relationship with a media source. The asset adds
// project-specific naming, bin membership, and import time. All technical
// metadata lives in the media module and is reached through sourceId.
//
// Removing an asset removes only this project reference; it never deletes the
// source file or the media source record.
//
// The default value is invalid. Use create().
class MediaAsset final
{
public:
    MediaAsset() = default;

    [[nodiscard]] static core::errors::Result<MediaAsset>
    create(core::types::MediaId id, MediaAssetInfo info);

    // Generates a new UUIDv7 media identity.
    [[nodiscard]] static core::errors::Result<MediaAsset>
    create(MediaAssetInfo info);

    [[nodiscard]] const core::types::MediaId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const core::types::MediaSourceId &sourceId() const noexcept
    {
        return sourceId_;
    }

    [[nodiscard]] const std::string &displayName() const noexcept
    {
        return displayName_;
    }

    [[nodiscard]] const core::types::MediaBinId &binId() const noexcept
    {
        return binId_;
    }

    [[nodiscard]] WallClockTime importedAt() const noexcept
    {
        return importedAt_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<MediaAsset>
    withBin(core::types::MediaBinId binId) const;

    [[nodiscard]] core::errors::Result<MediaAsset>
    withDisplayName(std::string displayName) const;

    friend bool operator==(const MediaAsset &lhs, const MediaAsset &rhs) = default;

private:
    MediaAsset(core::types::MediaId id, MediaAssetInfo info);

    core::types::MediaId id_{};
    core::types::MediaSourceId sourceId_{};
    std::string displayName_;
    core::types::MediaBinId binId_{};
    WallClockTime importedAt_{};
};

} // namespace keymist::project
