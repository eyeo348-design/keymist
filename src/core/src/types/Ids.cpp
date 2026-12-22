#include "keymist/core/types/Ids.h"

#include "keymist/core/errors/Error.h"
#include "keymist/core/uuid/UuidGenerator.h"

namespace keymist::core::types
{

namespace
{

core::errors::Error invalidIdentifier()
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   core::errors::ErrorCategory::Core,
                                   "Identifier must not be the Nil UUID")
        .withModule("core.types");
}

} // namespace

template <typename Tag>
core::errors::Result<StrongId<Tag>>
StrongId<Tag>::fromUuid(uuid::Uuid value)
{
    if (value.isNil())
    {
        return core::errors::Result<StrongId>::failure(invalidIdentifier());
    }

    return core::errors::Result<StrongId>::success(StrongId(value));
}

template <typename Tag>
core::errors::Result<StrongId<Tag>> StrongId<Tag>::generate()
{
    const auto generated = uuid::generateV7();

    if (!generated)
    {
        return core::errors::Result<StrongId>::failure(generated.error());
    }

    return core::errors::Result<StrongId>::success(StrongId(generated.value()));
}

template class StrongId<detail::ProjectIdTag>;
template class StrongId<detail::MediaIdTag>;
template class StrongId<detail::MediaSourceIdTag>;
template class StrongId<detail::TrackIdTag>;
template class StrongId<detail::ClipIdTag>;
template class StrongId<detail::MarkerIdTag>;
template class StrongId<detail::LinkGroupIdTag>;
template class StrongId<detail::EffectIdTag>;
template class StrongId<detail::KeyframeIdTag>;
template class StrongId<detail::SequenceIdTag>;
template class StrongId<detail::MediaBinIdTag>;
template class StrongId<detail::VideoPresetIdTag>;

} // namespace keymist::core::types
