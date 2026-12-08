#include "keymist/project/Sequence.h"

#include "ProjectError.h"

#include <utility>

namespace keymist::project
{

Sequence::Sequence(core::types::SequenceId id, std::string name,
                   core::video::SequenceConfig config)
    : id_(id), name_(std::move(name)), config_(config)
{
}

core::errors::Result<Sequence>
Sequence::create(core::types::SequenceId id, std::string name,
                 core::video::SequenceConfig config)
{
    if (!id.isValid())
    {
        return core::errors::Result<Sequence>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid sequence",
                                 "sequence identity must not be Nil"));
    }

    const auto nameResult = validateObjectName(name, "sequence");

    if (!nameResult)
    {
        return core::errors::Result<Sequence>::failure(nameResult.error());
    }

    if (!config.isValid())
    {
        return core::errors::Result<Sequence>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid sequence",
                                 "sequence configuration must be valid"));
    }

    return core::errors::Result<Sequence>::success(
        Sequence(id, std::move(name), config));
}

core::errors::Result<Sequence>
Sequence::create(std::string name, core::video::SequenceConfig config)
{
    const auto id = core::types::SequenceId::generate();

    if (!id)
    {
        return core::errors::Result<Sequence>::failure(
            id.error().withContext("creating sequence"));
    }

    return create(id.value(), std::move(name), config);
}

bool Sequence::isValid() const noexcept
{
    if (!id_.isValid() || !isValidObjectName(name_) || !config_.isValid())
    {
        return false;
    }

    for (const Track &track : tracks_)
    {
        if (!track.isValid())
        {
            return false;
        }
    }

    return true;
}

core::errors::Result<void> Sequence::rename(std::string name)
{
    const auto result = validateObjectName(name, "sequence");

    if (!result)
    {
        return core::errors::Result<void>::failure(result.error());
    }

    name_ = std::move(name);
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
Sequence::setConfig(core::video::SequenceConfig config)
{
    if (!config.isValid())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid sequence",
                                 "sequence configuration must be valid"));
    }

    config_ = config;
    return core::errors::Result<void>::success();
}

core::errors::Result<void> Sequence::addTrack(Track track)
{
    if (!track.isValid())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid track",
                                 "track must be valid before it is added"));
    }

    for (const Track &existing : tracks_)
    {
        if (existing.id() == track.id())
        {
            return core::errors::Result<void>::failure(
                detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                     "Duplicate track identity",
                                     "a track with this identity already exists "
                                     "in the sequence"));
        }

        if (existing.type() == track.type() &&
            existing.order() == track.order())
        {
            return core::errors::Result<void>::failure(
                detail::projectError(
                    core::errors::ErrorCode::InvalidArgument,
                    "Duplicate track order",
                    "two tracks of the same type cannot share an order value"));
        }
    }

    tracks_.push_back(std::move(track));
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
Sequence::removeTrack(const core::types::TrackId &trackId)
{
    for (auto iterator = tracks_.begin(); iterator != tracks_.end(); ++iterator)
    {
        if (iterator->id() != trackId)
        {
            continue;
        }

        if (!iterator->clips().empty())
        {
            return core::errors::Result<void>::failure(
                detail::projectError(
                    core::errors::ErrorCode::InvalidArgument,
                    "Track is not empty",
                    "remove the track's clips explicitly before removing it"));
        }

        tracks_.erase(iterator);
        return core::errors::Result<void>::success();
    }

    return core::errors::Result<void>::failure(
        detail::projectError(core::errors::ErrorCode::InvalidArgument,
                             "Unknown track",
                             "no track with this identity exists in the "
                             "sequence"));
}

const Track *Sequence::findTrack(const core::types::TrackId &trackId) const noexcept
{
    for (const Track &track : tracks_)
    {
        if (track.id() == trackId)
        {
            return &track;
        }
    }

    return nullptr;
}

Track *Sequence::findTrack(const core::types::TrackId &trackId) noexcept
{
    for (Track &track : tracks_)
    {
        if (track.id() == trackId)
        {
            return &track;
        }
    }

    return nullptr;
}

} // namespace keymist::project
