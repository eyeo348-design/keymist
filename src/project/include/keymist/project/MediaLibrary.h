#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/project/MediaAsset.h"
#include "keymist/project/MediaBin.h"

#include <string>
#include <vector>

namespace keymist::project
{

// The project's media library: one root bin, nested bins, and media assets.
//
// Ownership rules:
// - Exactly one root bin exists and has no parent.
// - Every other bin names an existing parent and cannot form a cycle.
// - Each asset belongs to exactly one existing bin.
// - Asset identity is independent of its bin, path, and display name.
//
// The library never touches the filesystem. It does not import, probe, or
// relink media, and removing an asset never deletes the source file.
//
// The default value is invalid. Use create().
class MediaLibrary final
{
public:
    MediaLibrary() = default;

    [[nodiscard]] static core::errors::Result<MediaLibrary>
    create(std::string rootBinName = "Media");

    [[nodiscard]] static core::errors::Result<MediaLibrary>
    create(core::types::MediaBinId rootBinId, std::string rootBinName);

    // Full factory for loaded data and tests. Adopts the supplied bins and
    // assets without regenerating identities. The bins must contain exactly one
    // root bin matching rootBinId, every parent and asset bin must exist, and
    // all identities must be unique.
    [[nodiscard]] static core::errors::Result<MediaLibrary>
    create(core::types::MediaBinId rootBinId, std::vector<MediaBin> bins,
           std::vector<MediaAsset> assets);

    [[nodiscard]] const core::types::MediaBinId &rootBinId() const noexcept
    {
        return rootBinId_;
    }

    [[nodiscard]] const std::vector<MediaBin> &bins() const noexcept
    {
        return bins_;
    }

    [[nodiscard]] const std::vector<MediaAsset> &assets() const noexcept
    {
        return assets_;
    }

    [[nodiscard]] const MediaBin *findBin(const core::types::MediaBinId &binId) const
        noexcept;
    [[nodiscard]] MediaBin *findBin(const core::types::MediaBinId &binId) noexcept;

    [[nodiscard]] const MediaAsset *
    findAsset(const core::types::MediaId &mediaId) const noexcept;
    [[nodiscard]] MediaAsset *findAsset(const core::types::MediaId &mediaId) noexcept;

    [[nodiscard]] bool isValid() const noexcept;

    // Adds a child bin below an existing bin. Use rootBinId() for a top-level
    // folder. Returns the new stable bin identity.
    [[nodiscard]] core::errors::Result<core::types::MediaBinId>
    addBin(std::string name, core::types::MediaBinId parentId);

    // Rejects the root bin and any bin that still contains child bins or
    // assets. Removing a bin never touches media files.
    [[nodiscard]] core::errors::Result<void>
    removeBin(const core::types::MediaBinId &binId);

    [[nodiscard]] core::errors::Result<void>
    renameBin(const core::types::MediaBinId &binId, std::string name);

    // Rejects a move that would make a bin its own ancestor or that targets a
    // missing parent. The root bin cannot be moved.
    [[nodiscard]] core::errors::Result<void>
    moveBin(const core::types::MediaBinId &binId,
            const core::types::MediaBinId &newParentId);

    [[nodiscard]] core::errors::Result<void> addAsset(MediaAsset asset);

    [[nodiscard]] core::errors::Result<void>
    removeAsset(const core::types::MediaId &mediaId);

    [[nodiscard]] core::errors::Result<void>
    renameAsset(const core::types::MediaId &mediaId, std::string displayName);

    [[nodiscard]] core::errors::Result<void>
    moveAsset(const core::types::MediaId &mediaId, const core::types::MediaBinId &binId);

    friend bool operator==(const MediaLibrary &lhs,
                           const MediaLibrary &rhs) = default;

private:
    MediaLibrary(core::types::MediaBinId rootBinId, std::vector<MediaBin> bins);

    [[nodiscard]] bool
    wouldCreateCycle(const core::types::MediaBinId &binId,
                     const core::types::MediaBinId &newParentId) const noexcept;

    core::types::MediaBinId rootBinId_{};
    std::vector<MediaBin> bins_;
    std::vector<MediaAsset> assets_;
};

} // namespace keymist::project
