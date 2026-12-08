#include "keymist/project/ProjectSettings.h"

#include "keymist/core/errors/ErrorCode.h"

#include <utility>

namespace keymist::project
{

ProjectSettings ProjectSettings::defaults()
{
    return ProjectSettings(core::video::SequenceConfig::defaultConfig());
}

core::errors::Result<ProjectSettings>
ProjectSettings::create(core::video::SequenceConfig defaultSequenceConfig)
{
    if (!defaultSequenceConfig.isValid())
    {
        return core::errors::Result<ProjectSettings>::failure(
            core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                    "Invalid project settings")
                .withModule("project")
                .withDetail("default sequence configuration must be valid"));
    }

    return core::errors::Result<ProjectSettings>::success(
        ProjectSettings(defaultSequenceConfig));
}

core::errors::Result<ProjectSettings>
ProjectSettings::withDefaultSequenceConfig(core::video::SequenceConfig config) const
{
    if (!config.isValid())
    {
        return core::errors::Result<ProjectSettings>::failure(
            core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                    "Invalid project settings")
                .withModule("project")
                .withDetail("default sequence configuration must be valid"));
    }

    ProjectSettings copy = *this;
    copy.defaultSequenceConfig_ = config;
    return core::errors::Result<ProjectSettings>::success(std::move(copy));
}

} // namespace keymist::project
