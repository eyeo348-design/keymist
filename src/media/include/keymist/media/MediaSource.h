#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/media/ImageMetadata.h"
#include "keymist/media/MediaFormat.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/MediaStream.h"
#include "keymist/media/MediaTypes.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace keymist::media
{

// Construction data for a media source. A source is independent of any project
// and can be shared by several project media assets. Technical metadata is
// owned here, not duplicated in the project layer.
struct MediaSourceInfo
{
    std::string originalFileName;
    MediaSourceType sourceType = MediaSourceType::LocalFile;
    MediaCategory category = MediaCategory::Unknown;
    MediaLocation location;
    MediaFileIdentity fileIdentity;
    std::optional<MediaFormat> format;
    std::optional<core::types::TimeValue> duration;
    MetadataStatus status = MetadataStatus::Unknown;
    std::optional<ImageMetadata> image;
    std::vector<MediaStream> streams;
};

// A partial metadata update produced by a future analysis service. Only fields
// with a value are replaced; absent fields keep their current value. The update
// never clears a value and never turns a detected value into an unknown one by
// accident. The caller decides explicitly which fields to provide.
struct MediaSourceUpdate
{
    std::optional<MediaCategory> category;
    std::optional<MediaFormat> format;
    std::optional<core::types::TimeValue> duration;
    std::optional<MetadataStatus> status;
    std::optional<MediaFileIdentity> fileIdentity;
    std::optional<ImageMetadata> image;
    std::optional<std::vector<MediaStream>> streams;
};

// An imported or otherwise represented media source. It describes the source,
// not how it is used in a project. Identity is a stable MediaSourceId and is
// never derived from a filename, path, stream index, or detected metadata.
//
// The default value is invalid. Use create().
class MediaSource final
{
public:
    MediaSource() = default;

    [[nodiscard]] static core::errors::Result<MediaSource>
    create(core::types::MediaSourceId id, MediaSourceInfo info);

    // Generates a new UUIDv7 source identity.
    [[nodiscard]] static core::errors::Result<MediaSource>
    create(MediaSourceInfo info);

    [[nodiscard]] const core::types::MediaSourceId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const std::string &originalFileName() const noexcept
    {
        return originalFileName_;
    }

    [[nodiscard]] MediaSourceType sourceType() const noexcept
    {
        return sourceType_;
    }

    [[nodiscard]] MediaCategory category() const noexcept
    {
        return category_;
    }

    [[nodiscard]] const MediaLocation &location() const noexcept
    {
        return location_;
    }

    [[nodiscard]] const MediaFileIdentity &fileIdentity() const noexcept
    {
        return fileIdentity_;
    }

    [[nodiscard]] const std::optional<MediaFormat> &format() const noexcept
    {
        return format_;
    }

    [[nodiscard]] const std::optional<core::types::TimeValue> &
    duration() const noexcept
    {
        return duration_;
    }

    [[nodiscard]] MetadataStatus status() const noexcept
    {
        return status_;
    }

    [[nodiscard]] const std::optional<ImageMetadata> &image() const noexcept
    {
        return image_;
    }

    [[nodiscard]] const std::vector<MediaStream> &streams() const noexcept
    {
        return streams_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] std::size_t streamCount() const noexcept
    {
        return streams_.size();
    }

    [[nodiscard]] std::size_t streamCount(StreamType type) const noexcept;

    [[nodiscard]] bool hasStreamType(StreamType type) const noexcept
    {
        return streamCount(type) > 0;
    }

    [[nodiscard]] bool hasVideoStream() const noexcept
    {
        return hasStreamType(StreamType::Video);
    }

    [[nodiscard]] bool hasAudioStream() const noexcept
    {
        return hasStreamType(StreamType::Audio);
    }

    // Finds a stream by its source-local index. Returns nullptr when absent.
    [[nodiscard]] const MediaStream *
    findStream(std::uint32_t index) const noexcept;

    // Updates the location without changing identity. The location must be
    // valid; availability is part of the location.
    [[nodiscard]] core::errors::Result<MediaSource>
    withLocation(MediaLocation location) const;

    [[nodiscard]] core::errors::Result<MediaSource>
    withAvailability(MediaAvailability availability) const;

    // Changes the current path and marks the source Unverified while preserving
    // identity and all detected metadata.
    [[nodiscard]] core::errors::Result<MediaSource>
    relinked(std::filesystem::path newPath) const;

    // Applies a partial update. Only provided fields are replaced. The result is
    // revalidated before it is returned.
    [[nodiscard]] core::errors::Result<MediaSource>
    withUpdate(const MediaSourceUpdate &update) const;

    friend bool operator==(const MediaSource &lhs,
                           const MediaSource &rhs) = default;

private:
    MediaSource(core::types::MediaSourceId id, MediaSourceInfo info);

    [[nodiscard]] bool hasDuplicateStreamIndex() const noexcept;

    core::types::MediaSourceId id_{};
    std::string originalFileName_;
    MediaSourceType sourceType_ = MediaSourceType::LocalFile;
    MediaCategory category_ = MediaCategory::Unknown;
    MediaLocation location_{};
    MediaFileIdentity fileIdentity_{};
    std::optional<MediaFormat> format_;
    std::optional<core::types::TimeValue> duration_;
    MetadataStatus status_ = MetadataStatus::Unknown;
    std::optional<ImageMetadata> image_;
    std::vector<MediaStream> streams_;
};

} // namespace keymist::media
