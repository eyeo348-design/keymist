#include "keymist/project/Clip.h"

#include "ProjectError.h"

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

} // namespace

Clip::Clip(core::types::ClipId id, core::types::MediaId mediaId,
           core::types::TimeValue timelineStart, core::types::TimeRange sourceRange,
           std::string name)
    : id_(id), mediaId_(mediaId), timelineStart_(timelineStart),
      sourceRange_(sourceRange), name_(std::move(name))
{
}

core::errors::Result<Clip>
Clip::create(core::types::ClipId id, core::types::MediaId mediaId,
             core::types::TimeValue timelineStart, core::types::TimeRange sourceRange,
             std::string name)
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

    if (!name.empty())
    {
        const auto nameResult = validateObjectName(name, "clip");

        if (!nameResult)
        {
            return core::errors::Result<Clip>::failure(nameResult.error());
        }
    }

    return core::errors::Result<Clip>::success(
        Clip(id, mediaId, timelineStart, sourceRange, std::move(name)));
}

core::errors::Result<Clip>
Clip::create(core::types::MediaId mediaId, core::types::TimeValue timelineStart,
             core::types::TimeRange sourceRange, std::string name)
{
    const auto id = core::types::ClipId::generate();

    if (!id)
    {
        return core::errors::Result<Clip>::failure(
            id.error().withContext("creating clip"));
    }

    return create(id.value(), mediaId, timelineStart, sourceRange,
                  std::move(name));
}

bool Clip::isValid() const noexcept
{
    return id_.isValid() && mediaId_.isValid() &&
           !timelineStart_.isNegative() && !sourceRange_.isEmpty() &&
           !sourceRange_.start().isNegative() &&
           (name_.empty() || isValidObjectName(name_));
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

Clip Clip::withEnabled(bool enabled) const
{
    Clip copy = *this;
    copy.enabled_ = enabled;
    return copy;
}

} // namespace keymist::project
