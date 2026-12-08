#include "keymist/project/ProjectMetadata.h"

#include "keymist/core/errors/ErrorCode.h"

#include <string>
#include <utility>

namespace keymist::project
{

namespace
{

core::errors::Error metadataError(std::string message, std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   std::move(message))
        .withModule("project")
        .withDetail(std::move(detail));
}

} // namespace

ProjectMetadata::ProjectMetadata(std::string name, WallClockTime createdAt,
                                 WallClockTime modifiedAt,
                                 core::types::Version applicationVersion,
                                 core::types::Version formatVersion,
                                 std::string description, std::string author)
    : name_(std::move(name)), createdAt_(createdAt), modifiedAt_(modifiedAt),
      applicationVersion_(applicationVersion),
      formatVersion_(formatVersion), description_(std::move(description)),
      author_(std::move(author))
{
}

core::errors::Result<ProjectMetadata>
ProjectMetadata::create(std::string name, WallClockTime createdAt,
                        core::types::Version applicationVersion)
{
    return create(std::move(name), createdAt, createdAt, applicationVersion,
                  kProjectFormatVersion);
}

core::errors::Result<ProjectMetadata>
ProjectMetadata::create(std::string name, WallClockTime createdAt,
                        WallClockTime modifiedAt,
                        core::types::Version applicationVersion,
                        core::types::Version formatVersion, std::string description,
                        std::string author)
{
    const auto nameResult = validateObjectName(name, "project");

    if (!nameResult)
    {
        return core::errors::Result<ProjectMetadata>::failure(
            nameResult.error());
    }

    if (modifiedAt < createdAt)
    {
        return core::errors::Result<ProjectMetadata>::failure(
            metadataError("Invalid project metadata",
                          "modified time must not precede creation time"));
    }

    if (formatVersion.major() == 0)
    {
        return core::errors::Result<ProjectMetadata>::failure(
            metadataError("Invalid project metadata",
                          "format version major component must be non-zero"));
    }

    return core::errors::Result<ProjectMetadata>::success(
        ProjectMetadata(std::move(name), createdAt, modifiedAt,
                        applicationVersion, formatVersion,
                        std::move(description), std::move(author)));
}

bool ProjectMetadata::isValid() const noexcept
{
    return isValidObjectName(name_) && !(modifiedAt_ < createdAt_) &&
           formatVersion_.major() != 0;
}

core::errors::Result<ProjectMetadata>
ProjectMetadata::withName(std::string name) const
{
    const auto nameResult = validateObjectName(name, "project");

    if (!nameResult)
    {
        return core::errors::Result<ProjectMetadata>::failure(
            nameResult.error());
    }

    ProjectMetadata copy = *this;
    copy.name_ = std::move(name);
    return core::errors::Result<ProjectMetadata>::success(std::move(copy));
}

core::errors::Result<ProjectMetadata>
ProjectMetadata::withModifiedAt(WallClockTime modifiedAt) const
{
    if (modifiedAt < createdAt_)
    {
        return core::errors::Result<ProjectMetadata>::failure(
            metadataError("Invalid project metadata",
                          "modified time must not precede creation time"));
    }

    ProjectMetadata copy = *this;
    copy.modifiedAt_ = modifiedAt;
    return core::errors::Result<ProjectMetadata>::success(std::move(copy));
}

ProjectMetadata ProjectMetadata::withDescription(std::string description) const
{
    ProjectMetadata copy = *this;
    copy.description_ = std::move(description);
    return copy;
}

ProjectMetadata ProjectMetadata::withAuthor(std::string author) const
{
    ProjectMetadata copy = *this;
    copy.author_ = std::move(author);
    return copy;
}

} // namespace keymist::project
