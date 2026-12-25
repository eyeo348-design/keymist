#include "keymist/project/Track.h"

#include "ProjectError.h"

#include <algorithm>
#include <utility>

namespace keymist::project
{

Track::Track(core::types::TrackId id, std::string name, TrackType type,
             std::uint32_t order)
    : id_(id), name_(std::move(name)), type_(type), order_(order)
{
}

core::errors::Result<Track>
Track::create(core::types::TrackId id, std::string name, TrackType type,
              std::uint32_t order)
{
    if (!id.isValid())
    {
        return core::errors::Result<Track>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid track",
                                 "track identity must not be Nil"));
    }

    const auto nameResult = validateObjectName(name, "track");

    if (!nameResult)
    {
        return core::errors::Result<Track>::failure(nameResult.error());
    }

    if (!isKnownTrackType(type))
    {
        return core::errors::Result<Track>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid track", "track type is unknown"));
    }

    return core::errors::Result<Track>::success(
        Track(id, std::move(name), type, order));
}

core::errors::Result<Track>
Track::create(std::string name, TrackType type, std::uint32_t order)
{
    const auto id = core::types::TrackId::generate();

    if (!id)
    {
        return core::errors::Result<Track>::failure(
            id.error().withContext("creating track"));
    }

    return create(id.value(), std::move(name), type, order);
}

bool Track::isValid() const noexcept
{
    if (!id_.isValid() || !isValidObjectName(name_) || !isKnownTrackType(type_))
    {
        return false;
    }

    for (const Clip &clip : clips_)
    {
        if (!clip.isValid() ||
            !isClipTypeCompatibleWith(clip.type(), type_))
        {
            return false;
        }
    }

    return true;
}

core::types::TimeValue Track::contentEnd() const noexcept
{
    core::types::TimeValue result{};

    for (const Clip &clip : clips_)
    {
        if (clip.isValid() && clip.timelineEnd() > result)
        {
            result = clip.timelineEnd();
        }
    }

    return result;
}

std::vector<core::types::TimeRange> Track::gaps() const
{
    std::vector<const Clip *> ordered;
    ordered.reserve(clips_.size());

    for (const Clip &clip : clips_)
    {
        if (clip.isValid())
        {
            ordered.push_back(&clip);
        }
    }

    std::sort(ordered.begin(), ordered.end(),
              [](const Clip *lhs, const Clip *rhs)
              {
                  if (lhs->timelineStart() != rhs->timelineStart())
                  {
                      return lhs->timelineStart() < rhs->timelineStart();
                  }

                  return lhs->id() < rhs->id();
              });

    std::vector<core::types::TimeRange> result;
    core::types::TimeValue cursor{};

    for (const Clip *clip : ordered)
    {
        if (clip->timelineStart() > cursor)
        {
            const auto gap =
                core::types::TimeRange::fromBounds(cursor, clip->timelineStart());

            if (gap)
            {
                result.push_back(gap.value());
            }
        }

        if (clip->timelineEnd() > cursor)
        {
            cursor = clip->timelineEnd();
        }
    }

    return result;
}

core::errors::Result<void> Track::rename(std::string name)
{
    const auto result = validateObjectName(name, "track");

    if (!result)
    {
        return core::errors::Result<void>::failure(result.error());
    }

    name_ = std::move(name);
    return core::errors::Result<void>::success();
}

core::errors::Result<void> Track::setMuted(bool muted)
{
    if (muted && !isAudio())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid track state",
                                 "only audio tracks can be muted"));
    }

    muted_ = muted;
    return core::errors::Result<void>::success();
}

core::errors::Result<void> Track::addClip(Clip clip)
{
    if (!clip.isValid())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid clip",
                                 "clip must be valid before it is added"));
    }

    if (!isClipTypeCompatibleWith(clip.type(), type_))
    {
        return core::errors::Result<void>::failure(
            detail::projectError(
                core::errors::ErrorCode::InvalidArgument,
                "Incompatible clip",
                "clip type must match the track type"));
    }

    for (const Clip &existing : clips_)
    {
        if (existing.id() == clip.id())
        {
            return core::errors::Result<void>::failure(
                detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                     "Duplicate clip identity",
                                     "a clip with this identity already exists "
                                     "on the track"));
        }
    }

    clips_.push_back(std::move(clip));
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
Track::replaceClip(const core::types::ClipId &clipId, Clip replacement)
{
    if (!replacement.isValid())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid clip",
                                 "replacement clip must be valid"));
    }

    if (!isClipTypeCompatibleWith(replacement.type(), type_))
    {
        return core::errors::Result<void>::failure(
            detail::projectError(
                core::errors::ErrorCode::InvalidArgument,
                "Incompatible clip",
                "clip type must match the track type"));
    }

    for (auto iterator = clips_.begin(); iterator != clips_.end(); ++iterator)
    {
        if (iterator->id() == clipId)
        {
            *iterator = std::move(replacement);
            return core::errors::Result<void>::success();
        }
    }

    return core::errors::Result<void>::failure(
        detail::projectError(core::errors::ErrorCode::InvalidArgument,
                             "Unknown clip",
                             "no clip with this identity exists on the track"));
}

core::errors::Result<void>
Track::removeClip(const core::types::ClipId &clipId)
{
    for (auto iterator = clips_.begin(); iterator != clips_.end(); ++iterator)
    {
        if (iterator->id() == clipId)
        {
            clips_.erase(iterator);
            return core::errors::Result<void>::success();
        }
    }

    return core::errors::Result<void>::failure(
        detail::projectError(core::errors::ErrorCode::InvalidArgument,
                             "Unknown clip",
                             "no clip with this identity exists on the track"));
}

const Clip *Track::findClip(const core::types::ClipId &clipId) const noexcept
{
    for (const Clip &clip : clips_)
    {
        if (clip.id() == clipId)
        {
            return &clip;
        }
    }

    return nullptr;
}

Clip *Track::findClip(const core::types::ClipId &clipId) noexcept
{
    for (Clip &clip : clips_)
    {
        if (clip.id() == clipId)
        {
            return &clip;
        }
    }

    return nullptr;
}

} // namespace keymist::project
