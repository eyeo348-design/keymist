#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/video/VideoFormat.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace keymist::core::video
{

// Maximum display-name length in UTF-8 bytes. The limit is an application
// policy, not a property of the video configuration.
inline constexpr std::size_t kMaxPresetNameLength = 128;

// True when a user-defined preset name is acceptable. Names are not identities:
// duplicate names are allowed and never overwrite an unrelated preset.
[[nodiscard]] bool isValidPresetName(std::string_view name) noexcept;

// Returns a descriptive error when isValidPresetName() is false.
[[nodiscard]] core::errors::Result<void>
validatePresetName(std::string_view name);

// A user-defined reusable video configuration. Identity is the UUID, not the
// display name. Two presets may share a name or a numeric configuration while
// remaining distinct presets.
//
// Built-in profiles are separate immutable catalog entries in VideoStandards.h.
// This type therefore cannot overwrite a built-in definition.
class CustomVideoPreset final
{
public:
    // Creates a new preset with a generated UUIDv7 and validates the name and
    // format. Returns an error if UUID generation fails.
    [[nodiscard]] static core::errors::Result<CustomVideoPreset>
    create(std::string name, VideoFormat format);

    // Reconstructs a preset with an existing identity, for loading persisted
    // data. The id must be non-Nil, and the name and format must be valid.
    [[nodiscard]] static core::errors::Result<CustomVideoPreset>
    fromStored(types::VideoPresetId id, std::string name, VideoFormat format);

    [[nodiscard]] const types::VideoPresetId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const std::string &name() const noexcept
    {
        return name_;
    }

    [[nodiscard]] const VideoFormat &format() const noexcept
    {
        return format_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    // Identity is the UUID. Configuration equality ignores identity and name.
    [[nodiscard]] bool sameIdentity(const CustomVideoPreset &other) const noexcept
    {
        return id_ == other.id_;
    }

    [[nodiscard]] bool
    hasSameConfiguration(const CustomVideoPreset &other) const noexcept
    {
        return format_ == other.format_;
    }

private:
    friend class VideoPresetLibrary;

    CustomVideoPreset(types::VideoPresetId id, std::string name,
                      VideoFormat format);

    types::VideoPresetId id_{};
    std::string name_;
    VideoFormat format_{};
};

// An in-memory collection of user-defined presets. It does not persist to disk.
// Built-in profiles are not stored here, so user operations cannot modify or
// delete them.
class VideoPresetLibrary final
{
public:
    VideoPresetLibrary() = default;

    // Adds a preset. A duplicate UUID is rejected; duplicate names are allowed.
    [[nodiscard]] core::errors::Result<void> add(CustomVideoPreset preset);

    // Removes a user preset by identity. Unknown identities are errors.
    [[nodiscard]] core::errors::Result<void>
    remove(const types::VideoPresetId &id);

    // Renames a user preset. Unknown identities and invalid names are errors.
    [[nodiscard]] core::errors::Result<void>
    rename(const types::VideoPresetId &id, std::string name);

    [[nodiscard]] const CustomVideoPreset *
    find(const types::VideoPresetId &id) const noexcept;

    // All presets with the exact name. Duplicate names are expected and are
    // returned in insertion order.
    [[nodiscard]] std::vector<const CustomVideoPreset *>
    findByName(std::string_view name) const;

    [[nodiscard]] const std::vector<CustomVideoPreset> &
    presets() const noexcept
    {
        return presets_;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return presets_.size();
    }

private:
    std::vector<CustomVideoPreset> presets_;
};

} // namespace keymist::core::video
