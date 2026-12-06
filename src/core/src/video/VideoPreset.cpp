#include "keymist/core/video/VideoPreset.h"

#include "VideoError.h"

#include <string>
#include <string_view>
#include <utility>

namespace keymist::core::video
{

bool isValidPresetName(std::string_view name) noexcept
{
    if (name.empty() || name.size() > kMaxPresetNameLength)
    {
        return false;
    }

    if (name.front() == ' ' || name.back() == ' ')
    {
        return false;
    }

    bool hasNonSpace = false;

    for (const char character : name)
    {
        const unsigned char value = static_cast<unsigned char>(character);

        if (value < 0x20U || value == 0x7FU)
        {
            return false;
        }

        if (character != ' ')
        {
            hasNonSpace = true;
        }
    }

    return hasNonSpace;
}

core::errors::Result<void> validatePresetName(std::string_view name)
{
    if (name.empty())
    {
        return core::errors::Result<void>::failure(
            detail::videoError("Invalid preset name",
                               "name must not be empty"));
    }

    if (name.size() > kMaxPresetNameLength)
    {
        return core::errors::Result<void>::failure(
            detail::videoError("Invalid preset name",
                               "name must be at most 128 bytes"));
    }

    if (name.front() == ' ' || name.back() == ' ')
    {
        return core::errors::Result<void>::failure(
            detail::videoError("Invalid preset name",
                               "name must not begin or end with a space"));
    }

    bool hasNonSpace = false;

    for (const char character : name)
    {
        const unsigned char value = static_cast<unsigned char>(character);

        if (value < 0x20U || value == 0x7FU)
        {
            return core::errors::Result<void>::failure(
                detail::videoError("Invalid preset name",
                                   "name must not contain control characters"));
        }

        if (character != ' ')
        {
            hasNonSpace = true;
        }
    }

    if (!hasNonSpace)
    {
        return core::errors::Result<void>::failure(
            detail::videoError("Invalid preset name",
                               "name must contain a non-space character"));
    }

    return core::errors::Result<void>::success();
}

CustomVideoPreset::CustomVideoPreset(types::VideoPresetId id,
                                     std::string name, VideoFormat format)
    : id_(id), name_(std::move(name)), format_(format)
{
}

core::errors::Result<CustomVideoPreset>
CustomVideoPreset::create(std::string name, VideoFormat format)
{
    const auto nameResult = validatePresetName(name);

    if (!nameResult)
    {
        return core::errors::Result<CustomVideoPreset>::failure(
            nameResult.error());
    }

    if (!format.isValid())
    {
        return core::errors::Result<CustomVideoPreset>::failure(
            detail::videoError("Invalid video preset",
                               "video format must be valid"));
    }

    const auto id = types::VideoPresetId::generate();

    if (!id)
    {
        return core::errors::Result<CustomVideoPreset>::failure(
            id.error().withContext("creating custom video preset"));
    }

    return core::errors::Result<CustomVideoPreset>::success(
        CustomVideoPreset(id.value(), std::move(name), format));
}

core::errors::Result<CustomVideoPreset>
CustomVideoPreset::fromStored(types::VideoPresetId id, std::string name,
                              VideoFormat format)
{
    if (!id.isValid())
    {
        return core::errors::Result<CustomVideoPreset>::failure(
            detail::videoError("Invalid video preset",
                               "preset identity must not be Nil"));
    }

    const auto nameResult = validatePresetName(name);

    if (!nameResult)
    {
        return core::errors::Result<CustomVideoPreset>::failure(
            nameResult.error());
    }

    if (!format.isValid())
    {
        return core::errors::Result<CustomVideoPreset>::failure(
            detail::videoError("Invalid video preset",
                               "video format must be valid"));
    }

    return core::errors::Result<CustomVideoPreset>::success(
        CustomVideoPreset(id, std::move(name), format));
}

bool CustomVideoPreset::isValid() const noexcept
{
    return id_.isValid() && format_.isValid() &&
           isValidPresetName(name_);
}

core::errors::Result<void> VideoPresetLibrary::add(CustomVideoPreset preset)
{
    if (!preset.isValid())
    {
        return core::errors::Result<void>::failure(
            detail::videoError("Invalid video preset",
                               "preset identity, name, or format is invalid"));
    }

    if (find(preset.id()) != nullptr)
    {
        return core::errors::Result<void>::failure(
            detail::videoError("Invalid video preset",
                               "a preset with this identity already exists"));
    }

    presets_.push_back(std::move(preset));
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
VideoPresetLibrary::remove(const types::VideoPresetId &id)
{
    for (auto iterator = presets_.begin(); iterator != presets_.end();
         ++iterator)
    {
        if (iterator->id() == id)
        {
            presets_.erase(iterator);
            return core::errors::Result<void>::success();
        }
    }

    return core::errors::Result<void>::failure(
        detail::videoError("Unknown video preset",
                           "no user preset has the requested identity"));
}

core::errors::Result<void>
VideoPresetLibrary::rename(const types::VideoPresetId &id, std::string name)
{
    const auto nameResult = validatePresetName(name);

    if (!nameResult)
    {
        return core::errors::Result<void>::failure(nameResult.error());
    }

    for (CustomVideoPreset &preset : presets_)
    {
        if (preset.id() == id)
        {
            preset.name_ = std::move(name);
            return core::errors::Result<void>::success();
        }
    }

    return core::errors::Result<void>::failure(
        detail::videoError("Unknown video preset",
                           "no user preset has the requested identity"));
}

const CustomVideoPreset *
VideoPresetLibrary::find(const types::VideoPresetId &id) const noexcept
{
    for (const CustomVideoPreset &preset : presets_)
    {
        if (preset.id() == id)
        {
            return &preset;
        }
    }

    return nullptr;
}

std::vector<const CustomVideoPreset *>
VideoPresetLibrary::findByName(std::string_view name) const
{
    std::vector<const CustomVideoPreset *> matches;

    for (const CustomVideoPreset &preset : presets_)
    {
        if (std::string_view(preset.name()) == name)
        {
            matches.push_back(&preset);
        }
    }

    return matches;
}

} // namespace keymist::core::video
