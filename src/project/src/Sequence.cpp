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
    if (!id_.isValid() || !isValidObjectName(name_) || !config_.isValid() ||
        (explicitEnd_.has_value() && explicitEnd_->isNegative()))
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

    for (const Marker &marker : markers_)
    {
        if (!marker.isValid())
        {
            return false;
        }
    }

    return true;
}

core::types::TimeValue Sequence::contentEnd() const noexcept
{
    core::types::TimeValue result{};

    for (const Track &track : tracks_)
    {
        if (track.contentEnd() > result)
        {
            result = track.contentEnd();
        }
    }

    return result;
}

core::types::TimeValue Sequence::duration() const noexcept
{
    return explicitEnd_.value_or(contentEnd());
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

core::errors::Result<void>
Sequence::setExplicitEnd(std::optional<core::types::TimeValue> end)
{
    if (end.has_value() && end->isNegative())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid sequence duration",
                                 "explicit sequence end must not be negative"));
    }

    explicitEnd_ = end;
    return core::errors::Result<void>::success();
}

core::errors::Result<void> Sequence::addMarker(Marker marker)
{
    if (!marker.isValid())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid marker",
                                 "marker must be valid before it is added"));
    }

    for (const Marker &existing : markers_)
    {
        if (existing.id() == marker.id())
        {
            return core::errors::Result<void>::failure(
                detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                     "Duplicate marker identity",
                                     "a marker with this identity already exists "
                                     "in the sequence"));
        }
    }

    markers_.push_back(std::move(marker));
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
Sequence::removeMarker(const core::types::MarkerId &markerId)
{
    for (auto iterator = markers_.begin(); iterator != markers_.end();
         ++iterator)
    {
        if (iterator->id() == markerId)
        {
            markers_.erase(iterator);
            return core::errors::Result<void>::success();
        }
    }

    return core::errors::Result<void>::failure(
        detail::projectError(core::errors::ErrorCode::InvalidArgument,
                             "Unknown marker",
                             "no marker with this identity exists in the "
                             "sequence"));
}

const Marker *
Sequence::findMarker(const core::types::MarkerId &markerId) const noexcept
{
    for (const Marker &marker : markers_)
    {
        if (marker.id() == markerId)
        {
            return &marker;
        }
    }

    return nullptr;
}

Marker *Sequence::findMarker(const core::types::MarkerId &markerId) noexcept
{
    for (Marker &marker : markers_)
    {
        if (marker.id() == markerId)
        {
            return &marker;
        }
    }

    return nullptr;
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
