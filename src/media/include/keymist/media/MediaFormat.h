#pragma once

#include "keymist/core/errors/Result.h"

#include <optional>
#include <string>

namespace keymist::media
{

// Detected file or container format information. A format is not a codec: MP4
// is a container, H.264 is a video codec, and AAC is an audio codec. Codec
// information lives on MediaStream, not here.
//
// Detection is not implemented. These values describe what a future probing
// service reports; an unknown or undetected format is represented by an empty
// std::optional<MediaFormat> on MediaSource.
class MediaFormat final
{
public:
    MediaFormat() = default;

    // identifier and displayName must be non-empty, bounded, control-free text.
    // mimeType and fileExtension, when supplied, follow the same rule.
    [[nodiscard]] static core::errors::Result<MediaFormat>
    create(std::string identifier, std::string displayName,
           std::optional<std::string> mimeType = std::nullopt,
           std::optional<std::string> fileExtension = std::nullopt);

    [[nodiscard]] const std::string &identifier() const noexcept
    {
        return identifier_;
    }

    [[nodiscard]] const std::string &displayName() const noexcept
    {
        return displayName_;
    }

    [[nodiscard]] const std::optional<std::string> &mimeType() const noexcept
    {
        return mimeType_;
    }

    [[nodiscard]] const std::optional<std::string> &
    fileExtension() const noexcept
    {
        return fileExtension_;
    }

    [[nodiscard]] bool hasMimeType() const noexcept
    {
        return mimeType_.has_value();
    }

    [[nodiscard]] bool hasFileExtension() const noexcept
    {
        return fileExtension_.has_value();
    }

    [[nodiscard]] bool isValid() const noexcept;

    friend bool operator==(const MediaFormat &lhs, const MediaFormat &rhs) = default;

private:
    MediaFormat(std::string identifier, std::string displayName,
                std::optional<std::string> mimeType,
                std::optional<std::string> fileExtension);

    std::string identifier_;
    std::string displayName_;
    std::optional<std::string> mimeType_;
    std::optional<std::string> fileExtension_;
};

// Elementary codec identity. It is deliberately separate from MediaFormat so a
// container and its codecs are never conflated.
struct CodecInfo
{
    std::string identifier;
    std::string displayName;

    [[nodiscard]] static core::errors::Result<CodecInfo>
    create(std::string identifier, std::string displayName);

    [[nodiscard]] bool isValid() const noexcept;

    friend bool operator==(const CodecInfo &lhs, const CodecInfo &rhs) = default;
};

} // namespace keymist::media
