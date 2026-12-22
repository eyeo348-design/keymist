#include "keymist/project/Clip.h"

#include "ProjectError.h"

#include <cstddef>
#include <utility>

namespace keymist::project
{

namespace
{

core::errors::Error invalidClip(std::string detail)
{
    return detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                "Invalid clip", std::move(detail));
}

core::errors::Result<void>
validateLinkGroup(std::optional<core::types::LinkGroupId> linkGroup)
{
    if (linkGroup.has_value() && !linkGroup->isValid())
    {
        return core::errors::Result<void>::failure(
            invalidClip("link group identity must not be Nil"));
    }

    return core::errors::Result<void>::success();
}

} // namespace

Clip::Clip(core::types::ClipId id, core::types::MediaId mediaId, ClipType type,
           core::types::TimeValue timelineStart,
           core::types::TimeRange sourceRange, std::string name,
           std::optional<core::types::LinkGroupId> linkGroup)
    : id_(id), mediaId_(mediaId), type_(type), timelineStart_(timelineStart),
      sourceRange_(sourceRange), linkGroup_(linkGroup), name_(std::move(name))
{
}

core::errors::Result<Clip>
Clip::create(core::types::ClipId id, core::types::MediaId mediaId, ClipType type,
             core::types::TimeValue timelineStart,
             core::types::TimeRange sourceRange, std::string name,
             std::optional<core::types::LinkGroupId> linkGroup)
{
    if (!id.isValid())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("clip identity must not be Nil"));
    }

    if (!mediaId.isValid())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("source media identity must not be Nil"));
    }

    if (!isKnownClipType(type))
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("clip type is unknown"));
    }

    if (timelineStart.isNegative())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("timeline start must not be negative"));
    }

    if (sourceRange.isEmpty())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("source range must not be empty"));
    }

    if (sourceRange.start().isNegative())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("source range start must not be negative"));
    }

    const auto linkGroupResult = validateLinkGroup(linkGroup);

    if (!linkGroupResult)
    {
        return core::errors::Result<Clip>::failure(linkGroupResult.error());
    }

    if (!name.empty())
    {
        const auto nameResult = validateObjectName(name, "clip");

        if (!nameResult)
        {
            return core::errors::Result<Clip>::failure(nameResult.error());
        }
    }

    return core::errors::Result<Clip>::success(
        Clip(id, mediaId, type, timelineStart, sourceRange, std::move(name),
             linkGroup));
}

core::errors::Result<Clip>
Clip::create(core::types::MediaId mediaId, ClipType type,
             core::types::TimeValue timelineStart,
             core::types::TimeRange sourceRange, std::string name,
             std::optional<core::types::LinkGroupId> linkGroup)
{
    const auto id = core::types::ClipId::generate();

    if (!id)
    {
        return core::errors::Result<Clip>::failure(
            id.error().withContext("creating clip"));
    }

    return create(id.value(), mediaId, type, timelineStart, sourceRange,
                  std::move(name), linkGroup);
}

bool Clip::isValid() const noexcept
{
    if (!id_.isValid() || !mediaId_.isValid() || !isKnownClipType(type_) ||
        timelineStart_.isNegative() || sourceRange_.isEmpty() ||
        sourceRange_.start().isNegative() ||
        (linkGroup_.has_value() && !linkGroup_->isValid()) ||
        (!name_.empty() && !isValidObjectName(name_)))
    {
        return false;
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

core::errors::Result<Clip> Clip::withName(std::string name) const
{
    if (!name.empty())
    {
        const auto result = validateObjectName(name, "clip");

        if (!result)
        {
            return core::errors::Result<Clip>::failure(result.error());
        }
    }

    Clip copy = *this;
    copy.name_ = std::move(name);
    return core::errors::Result<Clip>::success(std::move(copy));
}

core::errors::Result<Clip>
Clip::withTimelineStart(core::types::TimeValue timelineStart) const
{
    if (timelineStart.isNegative())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("timeline start must not be negative"));
    }

    Clip copy = *this;
    copy.timelineStart_ = timelineStart;
    return core::errors::Result<Clip>::success(std::move(copy));
}

core::errors::Result<Clip>
Clip::withSourceRange(core::types::TimeRange sourceRange) const
{
    if (sourceRange.isEmpty())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("source range must not be empty"));
    }

    if (sourceRange.start().isNegative())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("source range start must not be negative"));
    }

    Clip copy = *this;
    copy.sourceRange_ = sourceRange;
    return core::errors::Result<Clip>::success(std::move(copy));
}

core::errors::Result<Clip>
Clip::withLinkGroup(std::optional<core::types::LinkGroupId> linkGroup) const
{
    const auto result = validateLinkGroup(linkGroup);

    if (!result)
    {
        return core::errors::Result<Clip>::failure(result.error());
    }

    Clip copy = *this;
    copy.linkGroup_ = linkGroup;
    return core::errors::Result<Clip>::success(std::move(copy));
}

core::errors::Result<Clip> Clip::withAddedMarker(Marker marker) const
{
    if (!marker.isValid())
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("marker must be valid before it is added"));
    }

    if (!sourceRange_.contains(marker.position()))
    {
        return core::errors::Result<Clip>::failure(
            invalidClip("marker position must be inside the clip's source "
                        "range"));
    }

    for (const Marker &existing : markers_)
    {
        if (existing.id() == marker.id())
        {
            return core::errors::Result<Clip>::failure(
                invalidClip("a marker with this identity already exists on the "
                            "clip"));
        }
    }

    Clip copy = *this;
    copy.markers_.push_back(std::move(marker));
    return core::errors::Result<Clip>::success(std::move(copy));
}

core::errors::Result<Clip>
Clip::withRemovedMarker(const core::types::MarkerId &markerId) const
{
    for (std::size_t index = 0; index < markers_.size(); ++index)
    {
        if (markers_[index].id() == markerId)
        {
            Clip copy = *this;
            copy.markers_.erase(copy.markers_.begin() +
                                static_cast<std::ptrdiff_t>(index));
            return core::errors::Result<Clip>::success(std::move(copy));
        }
    }

    return core::errors::Result<Clip>::failure(
        invalidClip("no marker with this identity exists on the clip"));
}

Clip Clip::withEnabled(bool enabled) const
{
    Clip copy = *this;
    copy.enabled_ = enabled;
    return copy;
}

} // namespace keymist::project
