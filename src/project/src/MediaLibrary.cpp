#include "keymist/project/MediaLibrary.h"

#include "ProjectError.h"

#include <algorithm>
#include <utility>

namespace keymist::project
{

namespace
{

core::errors::Error libraryError(std::string message, std::string detail)
{
    return detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                std::move(message), std::move(detail));
}

} // namespace

MediaLibrary::MediaLibrary(core::types::MediaBinId rootBinId,
                           std::vector<MediaBin> bins)
    : rootBinId_(rootBinId), bins_(std::move(bins))
{
}

core::errors::Result<MediaLibrary>
MediaLibrary::create(std::string rootBinName)
{
    const auto rootBin = MediaBin::create(std::move(rootBinName), std::nullopt);

    if (!rootBin)
    {
        return core::errors::Result<MediaLibrary>::failure(
            rootBin.error().withContext("creating media library"));
    }

    return create(rootBin.value().id(), rootBin.value().name());
}

core::errors::Result<MediaLibrary>
MediaLibrary::create(core::types::MediaBinId rootBinId, std::string rootBinName)
{
    const auto rootBin =
        MediaBin::create(rootBinId, std::move(rootBinName), std::nullopt);

    if (!rootBin)
    {
        return core::errors::Result<MediaLibrary>::failure(
            rootBin.error().withContext("creating media library"));
    }

    std::vector<MediaBin> bins;
    bins.push_back(rootBin.value());
    return core::errors::Result<MediaLibrary>::success(
        MediaLibrary(rootBinId, std::move(bins)));
}

const MediaBin *MediaLibrary::findBin(const core::types::MediaBinId &binId) const
    noexcept
{
    for (const MediaBin &bin : bins_)
    {
        if (bin.id() == binId)
        {
            return &bin;
        }
    }

    return nullptr;
}

MediaBin *MediaLibrary::findBin(const core::types::MediaBinId &binId) noexcept
{
    for (MediaBin &bin : bins_)
    {
        if (bin.id() == binId)
        {
            return &bin;
        }
    }

    return nullptr;
}

const MediaAsset *
MediaLibrary::findAsset(const core::types::MediaId &mediaId) const noexcept
{
    for (const MediaAsset &asset : assets_)
    {
        if (asset.id() == mediaId)
        {
            return &asset;
        }
    }

    return nullptr;
}

MediaAsset *MediaLibrary::findAsset(const core::types::MediaId &mediaId) noexcept
{
    for (MediaAsset &asset : assets_)
    {
        if (asset.id() == mediaId)
        {
            return &asset;
        }
    }

    return nullptr;
}

bool MediaLibrary::isValid() const noexcept
{
    if (!rootBinId_.isValid())
    {
        return false;
    }

    const MediaBin *root = findBin(rootBinId_);

    if (root == nullptr || !root->isRoot() || !root->isValid())
    {
        return false;
    }

    for (std::size_t index = 0; index < bins_.size(); ++index)
    {
        const MediaBin &bin = bins_[index];

        if (!bin.isValid())
        {
            return false;
        }

        if (!bin.isRoot())
        {
            if (findBin(*bin.parentId()) == nullptr)
            {
                return false;
            }
        }

        for (std::size_t other = index + 1; other < bins_.size(); ++other)
        {
            if (bin.id() == bins_[other].id())
            {
                return false;
            }
        }
    }

    for (const MediaBin &bin : bins_)
    {
        std::size_t depth = 0;
        const MediaBin *current = &bin;

        while (!current->isRoot())
        {
            if (++depth > bins_.size())
            {
                return false;
            }

            current = findBin(*current->parentId());

            if (current == nullptr)
            {
                return false;
            }
        }
    }

    for (std::size_t index = 0; index < assets_.size(); ++index)
    {
        const MediaAsset &asset = assets_[index];

        if (!asset.isValid() || findBin(asset.binId()) == nullptr)
        {
            return false;
        }

        for (std::size_t other = index + 1; other < assets_.size(); ++other)
        {
            if (asset.id() == assets_[other].id())
            {
                return false;
            }
        }
    }

    return true;
}

bool MediaLibrary::wouldCreateCycle(
    const core::types::MediaBinId &binId,
    const core::types::MediaBinId &newParentId) const noexcept
{
    if (binId == newParentId)
    {
        return true;
    }

    const MediaBin *current = findBin(newParentId);
    std::size_t depth = 0;

    while (current != nullptr)
    {
        if (current->id() == binId)
        {
            return true;
        }

        if (current->isRoot() || ++depth > bins_.size())
        {
            return false;
        }

        current = findBin(*current->parentId());
    }

    return false;
}

core::errors::Result<core::types::MediaBinId>
MediaLibrary::addBin(std::string name, core::types::MediaBinId parentId)
{
    if (findBin(parentId) == nullptr)
    {
        return core::errors::Result<core::types::MediaBinId>::failure(
            libraryError("Unknown media bin parent",
                         "the parent bin does not exist in this library"));
    }

    const auto bin = MediaBin::create(std::move(name), parentId);

    if (!bin)
    {
        return core::errors::Result<core::types::MediaBinId>::failure(bin.error());
    }

    bins_.push_back(bin.value());
    return core::errors::Result<core::types::MediaBinId>::success(
        bin.value().id());
}

core::errors::Result<void>
MediaLibrary::removeBin(const core::types::MediaBinId &binId)
{
    if (binId == rootBinId_)
    {
        return core::errors::Result<void>::failure(
            libraryError("Cannot remove the root media bin",
                         "the media library must keep exactly one root bin"));
    }

    const auto iterator =
        std::find_if(bins_.begin(), bins_.end(),
                     [&binId](const MediaBin &bin) { return bin.id() == binId; });

    if (iterator == bins_.end())
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media bin",
                         "no bin with this identity exists in the library"));
    }

    for (const MediaBin &bin : bins_)
    {
        if (bin.parentId().has_value() && *bin.parentId() == binId)
        {
            return core::errors::Result<void>::failure(
                libraryError("Media bin is not empty",
                             "the bin still contains child bins"));
        }
    }

    for (const MediaAsset &asset : assets_)
    {
        if (asset.binId() == binId)
        {
            return core::errors::Result<void>::failure(
                libraryError("Media bin is not empty",
                             "the bin still contains media assets"));
        }
    }

    bins_.erase(iterator);
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaLibrary::renameBin(const core::types::MediaBinId &binId, std::string name)
{
    MediaBin *bin = findBin(binId);

    if (bin == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media bin",
                         "no bin with this identity exists in the library"));
    }

    const auto renamed = bin->withName(std::move(name));

    if (!renamed)
    {
        return core::errors::Result<void>::failure(renamed.error());
    }

    *bin = renamed.value();
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaLibrary::moveBin(const core::types::MediaBinId &binId,
                      const core::types::MediaBinId &newParentId)
{
    if (binId == rootBinId_)
    {
        return core::errors::Result<void>::failure(
            libraryError("Cannot move the root media bin",
                         "the root bin has no parent"));
    }

    MediaBin *bin = findBin(binId);

    if (bin == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media bin",
                         "no bin with this identity exists in the library"));
    }

    if (findBin(newParentId) == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media bin parent",
                         "the new parent bin does not exist"));
    }

    if (wouldCreateCycle(binId, newParentId))
    {
        return core::errors::Result<void>::failure(
            libraryError("Invalid media bin move",
                         "a bin cannot be moved below itself or one of its "
                         "descendants"));
    }

    const auto moved = bin->withParent(newParentId);

    if (!moved)
    {
        return core::errors::Result<void>::failure(moved.error());
    }

    *bin = moved.value();
    return core::errors::Result<void>::success();
}

core::errors::Result<void> MediaLibrary::addAsset(MediaAsset asset)
{
    if (!asset.isValid())
    {
        return core::errors::Result<void>::failure(
            libraryError("Invalid media asset",
                         "asset must be valid before it is added"));
    }

    if (findAsset(asset.id()) != nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Duplicate media identity",
                         "an asset with this identity already exists"));
    }

    if (findBin(asset.binId()) == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media bin",
                         "the asset references a bin that does not exist"));
    }

    assets_.push_back(std::move(asset));
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaLibrary::removeAsset(const core::types::MediaId &mediaId)
{
    const auto iterator = std::find_if(
        assets_.begin(), assets_.end(),
        [&mediaId](const MediaAsset &asset) { return asset.id() == mediaId; });

    if (iterator == assets_.end())
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media asset",
                         "no asset with this identity exists in the library"));
    }

    assets_.erase(iterator);
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaLibrary::renameAsset(const core::types::MediaId &mediaId,
                          std::string displayName)
{
    MediaAsset *asset = findAsset(mediaId);

    if (asset == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media asset",
                         "no asset with this identity exists in the library"));
    }

    const auto renamed = asset->withDisplayName(std::move(displayName));

    if (!renamed)
    {
        return core::errors::Result<void>::failure(renamed.error());
    }

    *asset = renamed.value();
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaLibrary::moveAsset(const core::types::MediaId &mediaId,
                        const core::types::MediaBinId &binId)
{
    MediaAsset *asset = findAsset(mediaId);

    if (asset == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media asset",
                         "no asset with this identity exists in the library"));
    }

    if (findBin(binId) == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media bin",
                         "the destination bin does not exist"));
    }

    const auto moved = asset->withBin(binId);

    if (!moved)
    {
        return core::errors::Result<void>::failure(moved.error());
    }

    *asset = moved.value();
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaLibrary::relinkAsset(const core::types::MediaId &mediaId,
                          std::filesystem::path newPath)
{
    MediaAsset *asset = findAsset(mediaId);

    if (asset == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media asset",
                         "no asset with this identity exists in the library"));
    }

    const auto relinked = asset->relinked(std::move(newPath));

    if (!relinked)
    {
        return core::errors::Result<void>::failure(relinked.error());
    }

    *asset = relinked.value();
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
MediaLibrary::setAssetAvailability(const core::types::MediaId &mediaId,
                                   MediaAvailability availability)
{
    MediaAsset *asset = findAsset(mediaId);

    if (asset == nullptr)
    {
        return core::errors::Result<void>::failure(
            libraryError("Unknown media asset",
                         "no asset with this identity exists in the library"));
    }

    if (!isKnownMediaAvailability(availability))
    {
        return core::errors::Result<void>::failure(
            libraryError("Invalid media availability",
                         "availability is unknown"));
    }

    const auto updated = asset->withAvailability(availability);

    if (!updated)
    {
        return core::errors::Result<void>::failure(updated.error());
    }

    *asset = updated.value();
    return core::errors::Result<void>::success();
}

} // namespace keymist::project
