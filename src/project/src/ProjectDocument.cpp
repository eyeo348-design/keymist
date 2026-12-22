#include "keymist/project/ProjectDocument.h"

#include "ProjectError.h"

#include <utility>

namespace keymist::project
{

ProjectDocument::ProjectDocument(core::types::ProjectId id,
                                 ProjectMetadata metadata,
                                 ProjectSettings settings,
                                 std::vector<Sequence> sequences,
                                 MediaLibrary mediaLibrary,
                                 keymist::media::MediaCatalog mediaCatalog)
    : id_(id), metadata_(std::move(metadata)),
      settings_(std::move(settings)), sequences_(std::move(sequences)),
      mediaLibrary_(std::move(mediaLibrary)),
      mediaCatalog_(std::move(mediaCatalog))
{
}

core::errors::Result<ProjectDocument>
ProjectDocument::create(core::types::ProjectId id, ProjectMetadata metadata,
                        ProjectSettings settings,
                        keymist::media::MediaCatalog mediaCatalog,
                        std::string rootBinName)
{
    if (!id.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "project identity must not be Nil"));
    }

    if (!metadata.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "project metadata must be valid"));
    }

    if (!settings.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "project settings must be valid"));
    }

    if (!mediaCatalog.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "media catalog must be valid"));
    }

    const auto library = MediaLibrary::create(std::move(rootBinName));

    if (!library)
    {
        return core::errors::Result<ProjectDocument>::failure(
            library.error().withContext("creating project"));
    }

    return create(id, std::move(metadata), std::move(settings), {},
                  library.value(), std::move(mediaCatalog));
}

core::errors::Result<ProjectDocument>
ProjectDocument::create(core::types::ProjectId id, ProjectMetadata metadata,
                        ProjectSettings settings, std::vector<Sequence> sequences,
                        MediaLibrary mediaLibrary,
                        keymist::media::MediaCatalog mediaCatalog)
{
    if (!id.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "project identity must not be Nil"));
    }

    if (!metadata.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "project metadata must be valid"));
    }

    if (!settings.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "project settings must be valid"));
    }

    if (!mediaLibrary.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "media library must be valid"));
    }

    if (!mediaCatalog.isValid())
    {
        return core::errors::Result<ProjectDocument>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "media catalog must be valid"));
    }

    for (std::size_t index = 0; index < sequences.size(); ++index)
    {
        if (!sequences[index].isValid())
        {
            return core::errors::Result<ProjectDocument>::failure(
                detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                     "Invalid project",
                                     "every sequence must be valid"));
        }

        for (std::size_t other = index + 1; other < sequences.size(); ++other)
        {
            if (sequences[index].id() == sequences[other].id())
            {
                return core::errors::Result<ProjectDocument>::failure(
                    detail::projectError(
                        core::errors::ErrorCode::InvalidArgument,
                        "Duplicate sequence identity",
                        "a sequence with this identity already exists"));
            }
        }
    }

    return core::errors::Result<ProjectDocument>::success(
        ProjectDocument(id, std::move(metadata), std::move(settings),
                        std::move(sequences), std::move(mediaLibrary),
                        std::move(mediaCatalog)));
}

core::errors::Result<ProjectDocument>
ProjectDocument::create(ProjectMetadata metadata, ProjectSettings settings,
                        keymist::media::MediaCatalog mediaCatalog,
                        std::string rootBinName)
{
    const auto id = core::types::ProjectId::generate();

    if (!id)
    {
        return core::errors::Result<ProjectDocument>::failure(
            id.error().withContext("creating project"));
    }

    return create(id.value(), std::move(metadata), std::move(settings),
                  std::move(mediaCatalog), std::move(rootBinName));
}

core::errors::Result<ProjectDocument>
ProjectDocument::createEmpty(std::string name, WallClockTime createdAt,
                             core::types::Version applicationVersion,
                             std::string rootBinName)
{
    const auto metadata =
        ProjectMetadata::create(std::move(name), createdAt, applicationVersion);

    if (!metadata)
    {
        return core::errors::Result<ProjectDocument>::failure(
            metadata.error().withContext("creating project"));
    }

    const auto settings = ProjectSettings::create(
        core::video::SequenceConfig::defaultConfig());

    if (!settings)
    {
        return core::errors::Result<ProjectDocument>::failure(
            settings.error().withContext("creating project"));
    }

    return create(metadata.value(), settings.value(), keymist::media::MediaCatalog{},
                  std::move(rootBinName));
}

bool ProjectDocument::isValid() const noexcept
{
    if (!id_.isValid() || !metadata_.isValid() || !settings_.isValid() ||
        !mediaLibrary_.isValid() || !mediaCatalog_.isValid())
    {
        return false;
    }

    for (std::size_t index = 0; index < sequences_.size(); ++index)
    {
        if (!sequences_[index].isValid())
        {
            return false;
        }

        for (std::size_t other = index + 1; other < sequences_.size(); ++other)
        {
            if (sequences_[index].id() == sequences_[other].id())
            {
                return false;
            }
        }
    }

    return true;
}

core::errors::Result<void>
ProjectDocument::setMetadata(ProjectMetadata metadata)
{
    if (!metadata.isValid())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "project metadata must be valid"));
    }

    metadata_ = std::move(metadata);
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
ProjectDocument::setSettings(ProjectSettings settings)
{
    if (!settings.isValid())
    {
        return core::errors::Result<void>::failure(
            detail::projectError(core::errors::ErrorCode::InvalidArgument,
                                 "Invalid project",
                                 "project settings must be valid"));
    }

    settings_ = std::move(settings);
    return core::errors::Result<void>::success();
}

core::errors::Result<core::types::SequenceId>
ProjectDocument::addSequence(std::string name, core::video::SequenceConfig config)
{
    const auto sequence = Sequence::create(std::move(name), config);

    if (!sequence)
    {
        return core::errors::Result<core::types::SequenceId>::failure(
            sequence.error());
    }

    for (const Sequence &existing : sequences_)
    {
        if (existing.id() == sequence.value().id())
        {
            return core::errors::Result<core::types::SequenceId>::failure(
                detail::projectError(
                    core::errors::ErrorCode::InvalidArgument,
                    "Duplicate sequence identity",
                    "a sequence with this identity already exists"));
        }
    }

    const auto id = sequence.value().id();
    sequences_.push_back(sequence.value());
    return core::errors::Result<core::types::SequenceId>::success(id);
}

core::errors::Result<core::types::SequenceId>
ProjectDocument::addSequence(std::string name)
{
    return addSequence(std::move(name), settings_.defaultSequenceConfig());
}

core::errors::Result<void>
ProjectDocument::removeSequence(const core::types::SequenceId &sequenceId)
{
    for (auto iterator = sequences_.begin(); iterator != sequences_.end();
         ++iterator)
    {
        if (iterator->id() != sequenceId)
        {
            continue;
        }

        if (!iterator->markers().empty())
        {
            return core::errors::Result<void>::failure(
                detail::projectError(
                    core::errors::ErrorCode::InvalidArgument,
                    "Sequence is not empty",
                    "remove the sequence's markers explicitly before removing "
                    "it"));
        }

        for (const Track &track : iterator->tracks())
        {
            if (!track.clips().empty())
            {
                return core::errors::Result<void>::failure(
                    detail::projectError(
                        core::errors::ErrorCode::InvalidArgument,
                        "Sequence is not empty",
                        "remove the sequence's clips explicitly before removing "
                        "it"));
            }
        }

        sequences_.erase(iterator);
        return core::errors::Result<void>::success();
    }

    return core::errors::Result<void>::failure(
        detail::projectError(core::errors::ErrorCode::InvalidArgument,
                             "Unknown sequence",
                             "no sequence with this identity exists in the "
                             "project"));
}

const Sequence *
ProjectDocument::findSequence(const core::types::SequenceId &sequenceId) const
    noexcept
{
    for (const Sequence &sequence : sequences_)
    {
        if (sequence.id() == sequenceId)
        {
            return &sequence;
        }
    }

    return nullptr;
}

Sequence *ProjectDocument::findSequence(const core::types::SequenceId &sequenceId)
    noexcept
{
    for (Sequence &sequence : sequences_)
    {
        if (sequence.id() == sequenceId)
        {
            return &sequence;
        }
    }

    return nullptr;
}

} // namespace keymist::project
