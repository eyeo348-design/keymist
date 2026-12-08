#include "keymist/project/MediaAsset.h"

#include "ProjectError.h"

#include <utility>

namespace keymist::project
{

MediaAsset::MediaAsset(core::types::MediaId id, MediaAssetInfo info)
    : id_(id), sourceId_(info.sourceId), displayName_(std::move(info.displayName)),
      binId_(info.binId), importedAt_(info.importedAt)
{
}

core::errors::Result<MediaAsset>
MediaAsset::create(core::types::MediaId id, MediaAssetInfo info)
{
    if (!id.isValid())
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "media identity must not be Nil"));
    }

    if (!info.sourceId.isValid())
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "media source identity must not be Nil"));
    }

    const auto displayNameResult =
        validateObjectName(info.displayName, "media asset");

    if (!displayNameResult)
    {
        return core::errors::Result<MediaAsset>::failure(
            displayNameResult.error());
    }

    if (!info.binId.isValid())
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "media bin identity must not be Nil"));
    }

    return core::errors::Result<MediaAsset>::success(
        MediaAsset(id, std::move(info)));
}

core::errors::Result<MediaAsset> MediaAsset::create(MediaAssetInfo info)
{
    const auto id = core::types::MediaId::generate();

    if (!id)
    {
        return core::errors::Result<MediaAsset>::failure(
            id.error().withContext("creating media asset"));
    }

    return create(id.value(), std::move(info));
}

bool MediaAsset::isValid() const noexcept
{
    return id_.isValid() && sourceId_.isValid() &&
           isValidObjectName(displayName_) && binId_.isValid();
}

core::errors::Result<MediaAsset>
MediaAsset::withBin(core::types::MediaBinId binId) const
{
    if (!binId.isValid())
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "media bin identity must not be Nil"));
    }

    MediaAsset copy = *this;
    copy.binId_ = binId;
    return core::errors::Result<MediaAsset>::success(std::move(copy));
}

core::errors::Result<MediaAsset>
MediaAsset::withDisplayName(std::string displayName) const
{
    const auto result = validateObjectName(displayName, "media asset");

    if (!result)
    {
        return core::errors::Result<MediaAsset>::failure(result.error());
    }

    MediaAsset copy = *this;
    copy.displayName_ = std::move(displayName);
    return core::errors::Result<MediaAsset>::success(std::move(copy));
}

} // namespace keymist::project
