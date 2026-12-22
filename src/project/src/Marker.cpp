#include "keymist/project/Marker.h"

#include "ProjectError.h"

#include <utility>

namespace keymist::project
{

namespace
{

core::errors::Error invalidMarker(std::string detail)
{
    return detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                "Invalid marker", std::move(detail));
}

} // namespace

Marker::Marker(core::types::MarkerId id, std::string name,
               core::types::TimeValue position)
    : id_(id), name_(std::move(name)), position_(position)
{
}

core::errors::Result<Marker>
Marker::create(core::types::MarkerId id, std::string name,
               core::types::TimeValue position)
{
    if (!id.isValid())
    {
        return core::errors::Result<Marker>::failure(
            invalidMarker("marker identity must not be Nil"));
    }

    if (position.isNegative())
    {
        return core::errors::Result<Marker>::failure(
            invalidMarker("marker position must not be negative"));
    }

    if (!name.empty())
    {
        const auto nameResult = validateObjectName(name, "marker");

        if (!nameResult)
        {
            return core::errors::Result<Marker>::failure(nameResult.error());
        }
    }

    return core::errors::Result<Marker>::success(
        Marker(id, std::move(name), position));
}

core::errors::Result<Marker>
Marker::create(std::string name, core::types::TimeValue position)
{
    const auto id = core::types::MarkerId::generate();

    if (!id)
    {
        return core::errors::Result<Marker>::failure(
            id.error().withContext("creating marker"));
    }

    return create(id.value(), std::move(name), position);
}

bool Marker::isValid() const noexcept
{
    return id_.isValid() && !position_.isNegative() &&
           (name_.empty() || isValidObjectName(name_));
}

core::errors::Result<Marker> Marker::withName(std::string name) const
{
    if (!name.empty())
    {
        const auto result = validateObjectName(name, "marker");

        if (!result)
        {
            return core::errors::Result<Marker>::failure(result.error());
        }
    }

    Marker copy = *this;
    copy.name_ = std::move(name);
    return core::errors::Result<Marker>::success(std::move(copy));
}

core::errors::Result<Marker>
Marker::withPosition(core::types::TimeValue position) const
{
    if (position.isNegative())
    {
        return core::errors::Result<Marker>::failure(
            invalidMarker("marker position must not be negative"));
    }

    Marker copy = *this;
    copy.position_ = position;
    return core::errors::Result<Marker>::success(std::move(copy));
}

} // namespace keymist::project
