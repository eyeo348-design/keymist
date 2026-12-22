#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/project/ProjectTypes.h"

#include <string>

namespace keymist::project
{

// A labeled point owned by a sequence or by one clip.
//
// Marker coordinates are owner-relative and use exact 240 kHz editing time:
// - A sequence marker position is a position on the sequence timeline.
// - A clip marker position is a source-local offset, in the same coordinate
//   space as Clip::sourceRange(). It moves with the clip and is not a timeline
//   position.
//
// The owning sequence or clip enforces uniqueness of MarkerId within its own
// marker collection. Marker identity is never derived from its position or
// name. An empty name means the marker is unlabeled.
//
// The default value is invalid. Use create().
class Marker final
{
public:
    Marker() = default;

    [[nodiscard]] static core::errors::Result<Marker>
    create(core::types::MarkerId id, std::string name,
           core::types::TimeValue position);

    [[nodiscard]] static core::errors::Result<Marker>
    create(std::string name, core::types::TimeValue position);

    [[nodiscard]] const core::types::MarkerId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const std::string &name() const noexcept
    {
        return name_;
    }

    [[nodiscard]] core::types::TimeValue position() const noexcept
    {
        return position_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<Marker> withName(std::string name) const;

    [[nodiscard]] core::errors::Result<Marker>
    withPosition(core::types::TimeValue position) const;

    friend bool operator==(const Marker &lhs, const Marker &rhs) = default;

private:
    Marker(core::types::MarkerId id, std::string name,
           core::types::TimeValue position);

    core::types::MarkerId id_{};
    std::string name_;
    core::types::TimeValue position_{};
};

} // namespace keymist::project
