#include "keymist/media/MediaFormat.h"

#include "MediaError.h"
#include "keymist/media/MediaTypes.h"

#include <utility>

namespace keymist::media
{

MediaFormat::MediaFormat(std::string identifier, std::string displayName,
                         std::optional<std::string> mimeType,
                         std::optional<std::string> fileExtension)
    : identifier_(std::move(identifier)), displayName_(std::move(displayName)),
      mimeType_(std::move(mimeType)), fileExtension_(std::move(fileExtension))
{
}

core::errors::Result<MediaFormat>
MediaFormat::create(std::string identifier, std::string displayName,
                    std::optional<std::string> mimeType,
                    std::optional<std::string> fileExtension)
{
    if (!isValidMetadataText(identifier))
    {
        return core::errors::Result<MediaFormat>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidMediaMetadata,
                               "Invalid media format",
                               "format identifier must be non-empty text"));
    }

    if (!isValidMetadataText(displayName))
    {
        return core::errors::Result<MediaFormat>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidMediaMetadata,
                               "Invalid media format",
                               "format display name must be non-empty text"));
    }

    if (mimeType.has_value() && !isValidMetadataText(*mimeType))
    {
        return core::errors::Result<MediaFormat>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidMediaMetadata,
                               "Invalid media format",
                               "MIME type must be non-empty text"));
    }

    if (fileExtension.has_value() && !isValidMetadataText(*fileExtension))
    {
        return core::errors::Result<MediaFormat>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidMediaMetadata,
                               "Invalid media format",
                               "file extension must be non-empty text"));
    }

    return core::errors::Result<MediaFormat>::success(MediaFormat(
        std::move(identifier), std::move(displayName), std::move(mimeType),
        std::move(fileExtension)));
}

bool MediaFormat::isValid() const noexcept
{
    return isValidMetadataText(identifier_) &&
           isValidMetadataText(displayName_) &&
           (!mimeType_.has_value() || isValidMetadataText(*mimeType_)) &&
           (!fileExtension_.has_value() ||
            isValidMetadataText(*fileExtension_));
}

core::errors::Result<CodecInfo> CodecInfo::create(std::string identifier,
                                                 std::string displayName)
{
    CodecInfo codec{std::move(identifier), std::move(displayName)};

    if (!codec.isValid())
    {
        return core::errors::Result<CodecInfo>::failure(
            detail::mediaError(core::errors::ErrorCode::InvalidMediaMetadata,
                               "Invalid codec information",
                               "codec identifier and display name must be "
                               "non-empty text"));
    }

    return core::errors::Result<CodecInfo>::success(std::move(codec));
}

bool CodecInfo::isValid() const noexcept
{
    return isValidMetadataText(identifier) &&
           isValidMetadataText(displayName);
}

} // namespace keymist::media
