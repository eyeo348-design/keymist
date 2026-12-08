#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/time/SampleRate.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/project/ProjectTypes.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace keymist::project
{

// Where an imported media asset currently lives and whether it is expected to
// be usable. Identity is the MediaId, never a path or filename.
//
// Availability is explicit metadata. Importing, probing, and relinking are
// separate future operations; this type does not touch the filesystem.
class MediaReference final
{
public:
    MediaReference() = default;

    [[nodiscard]] static core::errors::Result<MediaReference>
    create(std::filesystem::path originalPath,
           std::filesystem::path currentPath,
           MediaAvailability availability);

    [[nodiscard]] const std::filesystem::path &originalPath() const noexcept
    {
        return originalPath_;
    }

    [[nodiscard]] const std::filesystem::path &currentPath() const noexcept
    {
        return currentPath_;
    }

    [[nodiscard]] MediaAvailability availability() const noexcept
    {
        return availability_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] bool isAvailable() const noexcept
    {
        return availability_ == MediaAvailability::Available;
    }

    [[nodiscard]] bool isMissing() const noexcept
    {
        return availability_ == MediaAvailability::Missing;
    }

    [[nodiscard]] bool isUnknown() const noexcept
    {
        return availability_ == MediaAvailability::Unknown;
    }

    // Updates the resolved location without changing media identity. The caller
    // is responsible for deciding that the new location is the intended file.
    [[nodiscard]] core::errors::Result<MediaReference>
    relinked(std::filesystem::path newPath) const;

    [[nodiscard]] MediaReference
    withAvailability(MediaAvailability availability) const;

    friend bool operator==(const MediaReference &lhs,
                           const MediaReference &rhs) = default;

private:
    MediaReference(std::filesystem::path originalPath,
                   std::filesystem::path currentPath,
                   MediaAvailability availability);

    std::filesystem::path originalPath_;
    std::filesystem::path currentPath_;
    MediaAvailability availability_ = MediaAvailability::Unknown;
};

// Source metadata copied from an imported file. It is intentionally separate
// from sequence settings: a 60 fps source keeps its 60 fps metadata inside a
// 30 fps sequence.
//
// Missing optional values mean "not known yet", not zero. Media probing is not
// implemented in this task.
struct MediaSourceMetadata
{
    std::optional<core::types::TimeValue> duration;
    std::optional<core::video::SourceVideoInfo> video;
    std::optional<core::time::SampleRate> audioSampleRate;
    std::optional<std::uint16_t> audioChannelCount;

    [[nodiscard]] bool hasVideo() const noexcept
    {
        return video.has_value();
    }

    [[nodiscard]] bool hasAudio() const noexcept
    {
        return audioSampleRate.has_value() || audioChannelCount.has_value();
    }

    [[nodiscard]] bool hasUnknownMetadata() const noexcept
    {
        return !duration.has_value() && !video.has_value() &&
               !audioSampleRate.has_value() && !audioChannelCount.has_value();
    }

    [[nodiscard]] bool isValid() const noexcept;

    friend bool operator==(const MediaSourceMetadata &lhs,
                           const MediaSourceMetadata &rhs) = default;
};

// Construction data for an imported media asset. The display name may be empty,
// in which case the original filename is used.
struct MediaAssetInfo
{
    std::string originalFileName;
    std::string displayName;
    MediaType type = MediaType::Other;
    MediaReference reference;
    core::types::MediaBinId binId{};
    WallClockTime importedAt{};
    std::optional<std::uint64_t> fileSizeBytes;
    MediaSourceMetadata sourceMetadata;
};

// An imported media asset. The asset references the original file; the project
// does not own or duplicate its contents. Removing an asset from the project
// must never delete the source file.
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

    [[nodiscard]] const std::string &originalFileName() const noexcept
    {
        return originalFileName_;
    }

    [[nodiscard]] const std::string &displayName() const noexcept
    {
        return displayName_;
    }

    [[nodiscard]] MediaType type() const noexcept
    {
        return type_;
    }

    [[nodiscard]] const MediaReference &reference() const noexcept
    {
        return reference_;
    }

    [[nodiscard]] const core::types::MediaBinId &binId() const noexcept
    {
        return binId_;
    }

    [[nodiscard]] WallClockTime importedAt() const noexcept
    {
        return importedAt_;
    }

    [[nodiscard]] const std::optional<std::uint64_t> &
    fileSizeBytes() const noexcept
    {
        return fileSizeBytes_;
    }

    [[nodiscard]] const MediaSourceMetadata &sourceMetadata() const noexcept
    {
        return sourceMetadata_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<MediaAsset>
    relinked(std::filesystem::path newPath) const;

    [[nodiscard]] core::errors::Result<MediaAsset>
    withBin(core::types::MediaBinId binId) const;

    [[nodiscard]] core::errors::Result<MediaAsset>
    withAvailability(MediaAvailability availability) const;

    [[nodiscard]] core::errors::Result<MediaAsset>
    withDisplayName(std::string displayName) const;

    friend bool operator==(const MediaAsset &lhs, const MediaAsset &rhs) = default;

private:
    MediaAsset(core::types::MediaId id, MediaAssetInfo info);

    core::types::MediaId id_{};
    std::string originalFileName_;
    std::string displayName_;
    MediaType type_ = MediaType::Other;
    MediaReference reference_{};
    core::types::MediaBinId binId_{};
    WallClockTime importedAt_{};
    std::optional<std::uint64_t> fileSizeBytes_;
    MediaSourceMetadata sourceMetadata_;
};

} // namespace keymist::project
