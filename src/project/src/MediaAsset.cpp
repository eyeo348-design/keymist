#include "keymist/project/MediaAsset.h"

#include "ProjectError.h"

#include <utility>

namespace keymist::project
{

MediaReference::MediaReference(std::filesystem::path originalPath,
                               std::filesystem::path currentPath,
                               MediaAvailability availability)
    : originalPath_(std::move(originalPath)),
      currentPath_(std::move(currentPath)), availability_(availability)
{
}

core::errors::Result<MediaReference>
MediaReference::create(std::filesystem::path originalPath,
                       std::filesystem::path currentPath,
                       MediaAvailability availability)
{
    if (originalPath.empty())
    {
        return core::errors::Result<MediaReference>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media reference",
                                 "original path must not be empty"));
    }

    if (currentPath.empty())
    {
        return core::errors::Result<MediaReference>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media reference",
                                 "current path must not be empty"));
    }

    if (!isKnownMediaAvailability(availability))
    {
        return core::errors::Result<MediaReference>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media reference",
                                 "availability is unknown"));
    }

    return core::errors::Result<MediaReference>::success(
        MediaReference(std::move(originalPath), std::move(currentPath),
                       availability));
}

bool MediaReference::isValid() const noexcept
{
    return !originalPath_.empty() && !currentPath_.empty() &&
           isKnownMediaAvailability(availability_);
}

core::errors::Result<MediaReference>
MediaReference::relinked(std::filesystem::path newPath) const
{
    if (newPath.empty())
    {
        return core::errors::Result<MediaReference>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media relink",
                                 "new path must not be empty"));
    }

    return core::errors::Result<MediaReference>::success(
        MediaReference(originalPath_, std::move(newPath),
                       MediaAvailability::Available));
}

MediaReference
MediaReference::withAvailability(MediaAvailability availability) const
{
    MediaReference copy = *this;
    copy.availability_ = availability;
    return copy;
}

bool MediaSourceMetadata::isValid() const noexcept
{
    if (duration.has_value() && !duration->isPositive())
    {
        return false;
    }

    if (video.has_value() && !video->isValid())
    {
        return false;
    }

    if (audioSampleRate.has_value() && !audioSampleRate->isValid())
    {
        return false;
    }

    if (audioChannelCount.has_value() && *audioChannelCount == 0)
    {
        return false;
    }

    return true;
}

MediaAsset::MediaAsset(core::types::MediaId id, MediaAssetInfo info)
    : id_(id), originalFileName_(std::move(info.originalFileName)),
      displayName_(std::move(info.displayName)), type_(info.type),
      reference_(std::move(info.reference)), binId_(info.binId),
      importedAt_(info.importedAt), fileSizeBytes_(info.fileSizeBytes),
      sourceMetadata_(std::move(info.sourceMetadata))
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

    const auto fileNameResult =
        validateObjectName(info.originalFileName, "media file");

    if (!fileNameResult)
    {
        return core::errors::Result<MediaAsset>::failure(
            fileNameResult.error());
    }

    if (info.displayName.empty())
    {
        info.displayName = info.originalFileName;
    }

    const auto displayNameResult =
        validateObjectName(info.displayName, "media asset");

    if (!displayNameResult)
    {
        return core::errors::Result<MediaAsset>::failure(
            displayNameResult.error());
    }

    if (!isKnownMediaType(info.type))
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "media type is unknown"));
    }

    if (!info.reference.isValid())
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "media reference must be valid"));
    }

    if (!info.binId.isValid())
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "media bin identity must not be Nil"));
    }

    if (!info.sourceMetadata.isValid())
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "source metadata contains an invalid value"));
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
    return id_.isValid() && isValidObjectName(originalFileName_) &&
           isValidObjectName(displayName_) && isKnownMediaType(type_) &&
           reference_.isValid() && binId_.isValid() &&
           sourceMetadata_.isValid();
}

core::errors::Result<MediaAsset>
MediaAsset::relinked(std::filesystem::path newPath) const
{
    const auto reference = reference_.relinked(std::move(newPath));

    if (!reference)
    {
        return core::errors::Result<MediaAsset>::failure(
            reference.error().withContext("relinking media asset"));
    }

    MediaAsset copy = *this;
    copy.reference_ = reference.value();
    return core::errors::Result<MediaAsset>::success(std::move(copy));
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
MediaAsset::withAvailability(MediaAvailability availability) const
{
    if (!isKnownMediaAvailability(availability))
    {
        return core::errors::Result<MediaAsset>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media asset",
                                 "availability is unknown"));
    }

    MediaAsset copy = *this;
    copy.reference_ = reference_.withAvailability(availability);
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
