#include "keymist/project/MediaBin.h"

#include "ProjectError.h"

#include <utility>

namespace keymist::project
{

MediaBin::MediaBin(core::types::MediaBinId id, std::string name,
                   std::optional<core::types::MediaBinId> parentId)
    : id_(id), name_(std::move(name)), parentId_(parentId)
{
}

core::errors::Result<MediaBin>
MediaBin::create(core::types::MediaBinId id, std::string name,
                 std::optional<core::types::MediaBinId> parentId)
{
    if (!id.isValid())
    {
        return core::errors::Result<MediaBin>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid media bin",
                                 "bin identity must not be Nil"));
    }

    const auto nameResult = validateObjectName(name, "media bin");

    if (!nameResult)
    {
        return core::errors::Result<MediaBin>::failure(nameResult.error());
    }

    if (parentId.has_value())
    {
        if (!parentId->isValid())
        {
            return core::errors::Result<MediaBin>::failure(
                detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                     "Invalid media bin",
                                     "parent identity must not be Nil"));
        }

        if (*parentId == id)
        {
            return core::errors::Result<MediaBin>::failure(
                detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                     "Invalid media bin",
                                     "a bin cannot be its own parent"));
        }
    }

    return core::errors::Result<MediaBin>::success(
        MediaBin(id, std::move(name), parentId));
}

core::errors::Result<MediaBin>
MediaBin::create(std::string name, std::optional<core::types::MediaBinId> parentId)
{
    const auto id = core::types::MediaBinId::generate();

    if (!id)
    {
        return core::errors::Result<MediaBin>::failure(
            id.error().withContext("creating media bin"));
    }

    return create(id.value(), std::move(name), parentId);
}

bool MediaBin::isValid() const noexcept
{
    if (!id_.isValid() || !isValidObjectName(name_))
    {
        return false;
    }

    if (parentId_.has_value())
    {
        return parentId_->isValid() && *parentId_ != id_;
    }

    return true;
}

core::errors::Result<MediaBin> MediaBin::withName(std::string name) const
{
    const auto result = validateObjectName(name, "media bin");

    if (!result)
    {
        return core::errors::Result<MediaBin>::failure(result.error());
    }

    MediaBin copy = *this;
    copy.name_ = std::move(name);
    return core::errors::Result<MediaBin>::success(std::move(copy));
}

core::errors::Result<MediaBin>
MediaBin::withParent(std::optional<core::types::MediaBinId> parentId) const
{
    if (parentId.has_value())
    {
        if (!parentId->isValid())
        {
            return core::errors::Result<MediaBin>::failure(
                detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                     "Invalid media bin",
                                     "parent identity must not be Nil"));
        }

        if (*parentId == id_)
        {
            return core::errors::Result<MediaBin>::failure(
                detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                     "Invalid media bin",
                                     "a bin cannot be its own parent"));
        }
    }

    MediaBin copy = *this;
    copy.parentId_ = parentId;
    return core::errors::Result<MediaBin>::success(std::move(copy));
}

} // namespace keymist::project
