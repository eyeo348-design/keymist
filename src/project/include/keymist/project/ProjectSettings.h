#pragma once

#include "keymist/core/video/SequenceConfig.h"
#include "keymist/project/ProjectTypes.h"

namespace keymist::project
{

// Settings that belong to the project rather than to the application or an
// individual sequence.
//
// Keymist 0.1 keeps this deliberately small: the only project-level setting is
// the default sequence configuration used when a new sequence is created.
// Resolution, frame rate, pixel aspect ratio, and scan mode remain per-sequence
// values in keymist::core::video::SequenceConfig. Application preferences
// remain in the application configuration service.
//
// The default value is invalid. Use defaults() or create().
class ProjectSettings final
{
public:
    ProjectSettings() = default;

    // The Keymist 0.1 defaults: a 1920 x 1080, 30 fps, progressive sequence.
    [[nodiscard]] static ProjectSettings defaults();

    [[nodiscard]] static core::errors::Result<ProjectSettings>
    create(core::video::SequenceConfig defaultSequenceConfig);

    [[nodiscard]] const core::video::SequenceConfig &
    defaultSequenceConfig() const noexcept
    {
        return defaultSequenceConfig_;
    }

    [[nodiscard]] bool isValid() const noexcept
    {
        return defaultSequenceConfig_.isValid();
    }

    [[nodiscard]] core::errors::Result<ProjectSettings>
    withDefaultSequenceConfig(core::video::SequenceConfig config) const;

    friend bool operator==(const ProjectSettings &lhs,
                           const ProjectSettings &rhs) = default;

private:
    explicit ProjectSettings(core::video::SequenceConfig defaultSequenceConfig)
        : defaultSequenceConfig_(defaultSequenceConfig)
    {
    }

    core::video::SequenceConfig defaultSequenceConfig_{};
};

} // namespace keymist::project
