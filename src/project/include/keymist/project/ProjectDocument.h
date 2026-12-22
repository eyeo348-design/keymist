#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/Version.h"
#include "keymist/media/MediaCatalog.h"
#include "keymist/project/MediaLibrary.h"
#include "keymist/project/ProjectMetadata.h"
#include "keymist/project/ProjectSettings.h"
#include "keymist/project/Sequence.h"

#include <string>
#include <vector>

namespace keymist::project
{

// The in-memory root of a Keymist project.
//
// A ProjectDocument owns the project identity, descriptive metadata, project
// settings, every sequence, and the media library (bins and media assets).
// Nothing in this class reads or writes a project file, touches source media,
// uses Qt, or depends on the UI. Project-file serialization lives in
// keymist_project_io; probing, relinking, playback, and editing operations live
// in other layers.
//
// The document is a mutable value owned by one thread at a time. It contains no
// global state and no observers. Callers that need a dirty flag or undo history
// keep that outside the domain model.
//
// The default value is invalid. Use create() or createEmpty().
class ProjectDocument final
{
public:
    ProjectDocument() = default;

    [[nodiscard]] static core::errors::Result<ProjectDocument>
    create(core::types::ProjectId id, ProjectMetadata metadata,
           ProjectSettings settings, keymist::media::MediaCatalog mediaCatalog = {},
           std::string rootBinName = "Media");

    // Full factory for loaded data and tests. Every component is validated and
    // sequence identities must be unique. The media library is adopted as given;
    // it is never rebuilt from names, so bin and asset identities are preserved.
    [[nodiscard]] static core::errors::Result<ProjectDocument>
    create(core::types::ProjectId id, ProjectMetadata metadata,
           ProjectSettings settings, std::vector<Sequence> sequences,
           MediaLibrary mediaLibrary,
           keymist::media::MediaCatalog mediaCatalog);

    [[nodiscard]] static core::errors::Result<ProjectDocument>
    create(ProjectMetadata metadata, ProjectSettings settings,
           keymist::media::MediaCatalog mediaCatalog = {},
           std::string rootBinName = "Media");

    // Generates a project identity and creates default settings and metadata.
    [[nodiscard]] static core::errors::Result<ProjectDocument>
    createEmpty(std::string name, WallClockTime createdAt,
                core::types::Version applicationVersion,
                std::string rootBinName = "Media");

    [[nodiscard]] const core::types::ProjectId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const ProjectMetadata &metadata() const noexcept
    {
        return metadata_;
    }

    [[nodiscard]] const ProjectSettings &settings() const noexcept
    {
        return settings_;
    }

    [[nodiscard]] const std::vector<Sequence> &sequences() const noexcept
    {
        return sequences_;
    }

    [[nodiscard]] const MediaLibrary &mediaLibrary() const noexcept
    {
        return mediaLibrary_;
    }

    [[nodiscard]] MediaLibrary &mediaLibrary() noexcept
    {
        return mediaLibrary_;
    }

    [[nodiscard]] const keymist::media::MediaCatalog &
    mediaCatalog() const noexcept
    {
        return mediaCatalog_;
    }

    [[nodiscard]] keymist::media::MediaCatalog &mediaCatalog() noexcept
    {
        return mediaCatalog_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<void>
    setMetadata(ProjectMetadata metadata);

    [[nodiscard]] core::errors::Result<void>
    setSettings(ProjectSettings settings);

    [[nodiscard]] core::errors::Result<core::types::SequenceId>
    addSequence(std::string name, core::video::SequenceConfig config);

    // Uses settings().defaultSequenceConfig().
    [[nodiscard]] core::errors::Result<core::types::SequenceId>
    addSequence(std::string name);

    // Rejects removal while any track in the sequence still contains clips.
    [[nodiscard]] core::errors::Result<void>
    removeSequence(const core::types::SequenceId &sequenceId);

    [[nodiscard]] const Sequence *findSequence(const core::types::SequenceId &
                                                   sequenceId) const noexcept;
    [[nodiscard]] Sequence *findSequence(const core::types::SequenceId &sequenceId)
        noexcept;

    friend bool operator==(const ProjectDocument &lhs,
                           const ProjectDocument &rhs) = default;

private:
    ProjectDocument(core::types::ProjectId id, ProjectMetadata metadata,
                    ProjectSettings settings, std::vector<Sequence> sequences,
                    MediaLibrary mediaLibrary,
                    keymist::media::MediaCatalog mediaCatalog);

    core::types::ProjectId id_{};
    ProjectMetadata metadata_;
    ProjectSettings settings_;
    std::vector<Sequence> sequences_;
    MediaLibrary mediaLibrary_;
    keymist::media::MediaCatalog mediaCatalog_;
};

} // namespace keymist::project
