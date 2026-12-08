#include "keymist/media/MediaLocation.h"

#include "MediaError.h"

#include <utility>

namespace keymist::media
{

MediaLocation::MediaLocation(std::filesystem::path originalPath,
                             std::filesystem::path currentPath,
                             MediaAvailability availability)
    : originalPath_(std::move(originalPath)),
      currentPath_(std::move(currentPath)), availability_(availability)
{
}

core::errors::Result<MediaLocation>
MediaLocation::create(std::filesystem::path originalPath,
                      std::filesystem::path currentPath,
                      MediaAvailability availability)
{
    if (originalPath.empty())
    {
        return core::errors::Result<MediaLocation>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidArgument,
                               "Invalid media location",
                               "original path must not be empty"));
    }

    if (currentPath.empty())
    {
        return core::errors::Result<MediaLocation>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidArgument,
                               "Invalid media location",
                               "current path must not be empty"));
    }

    if (!isKnownMediaAvailability(availability))
    {
        return core::errors::Result<MediaLocation>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidArgument,
                               "Invalid media location",
                               "availability is unknown"));
    }

    return core::errors::Result<MediaLocation>::success(
        MediaLocation(std::move(originalPath), std::move(currentPath),
                      availability));
}

bool MediaLocation::isValid() const noexcept
{
    return !originalPath_.empty() && !currentPath_.empty() &&
           isKnownMediaAvailability(availability_);
}

core::errors::Result<MediaLocation>
MediaLocation::relinked(std::filesystem::path newPath) const
{
    if (newPath.empty())
    {
        return core::errors::Result<MediaLocation>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidArgument,
                               "Invalid media relink",
                               "new path must not be empty"));
    }

    // The file has not been inspected, so the honest state is Unverified.
    return core::errors::Result<MediaLocation>::success(MediaLocation(
        originalPath_, std::move(newPath), MediaAvailability::Unverified));
}

core::errors::Result<MediaLocation>
MediaLocation::withAvailability(MediaAvailability availability) const
{
    if (!isKnownMediaAvailability(availability))
    {
        return core::errors::Result<MediaLocation>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidArgument,
                               "Invalid media availability",
                               "availability is unknown"));
    }

    return core::errors::Result<MediaLocation>::success(
        MediaLocation(originalPath_, currentPath_, availability));
}

} // namespace keymist::media
