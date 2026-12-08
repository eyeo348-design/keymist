#pragma once

#include "keymist/core/types/Version.h"
#include "keymist/project/ProjectTypes.h"

#include <string>

namespace keymist::project
{

// Descriptive metadata for one project. Identity is not part of this value;
// ProjectDocument owns the ProjectId. Names are labels and may change without
// affecting references.
//
// Timestamps are wall-clock values, not media timestamps and not editing-time
// TimeValue values. They are never used as identities. Metadata is not modified
// by read operations; callers use explicit update methods.
//
// The default value has an empty name and is invalid. Use create().
class ProjectMetadata final
{
public:
    ProjectMetadata() = default;

    // Creates metadata with the current format version and modified time set to
    // the creation time. applicationVersion records the application that wrote
    // the project when it is later serialized.
    [[nodiscard]] static core::errors::Result<ProjectMetadata>
    create(std::string name, WallClockTime createdAt,
           core::types::Version applicationVersion);

    // Full factory for loaded data and tests. formatVersion must have a
    // non-zero major component and createdAt must not be later than modifiedAt.
    [[nodiscard]] static core::errors::Result<ProjectMetadata>
    create(std::string name, WallClockTime createdAt, WallClockTime modifiedAt,
           core::types::Version applicationVersion, core::types::Version formatVersion,
           std::string description = {}, std::string author = {});

    [[nodiscard]] const std::string &name() const noexcept
    {
        return name_;
    }

    [[nodiscard]] WallClockTime createdAt() const noexcept
    {
        return createdAt_;
    }

    [[nodiscard]] WallClockTime modifiedAt() const noexcept
    {
        return modifiedAt_;
    }

    [[nodiscard]] const core::types::Version &applicationVersion() const noexcept
    {
        return applicationVersion_;
    }

    [[nodiscard]] const core::types::Version &formatVersion() const noexcept
    {
        return formatVersion_;
    }

    [[nodiscard]] const std::string &description() const noexcept
    {
        return description_;
    }

    [[nodiscard]] const std::string &author() const noexcept
    {
        return author_;
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<ProjectMetadata>
    withName(std::string name) const;

    [[nodiscard]] core::errors::Result<ProjectMetadata>
    withModifiedAt(WallClockTime modifiedAt) const;

    [[nodiscard]] ProjectMetadata withDescription(std::string description) const;

    [[nodiscard]] ProjectMetadata withAuthor(std::string author) const;

    friend bool operator==(const ProjectMetadata &lhs,
                           const ProjectMetadata &rhs) = default;

private:
    ProjectMetadata(std::string name, WallClockTime createdAt,
                    WallClockTime modifiedAt, core::types::Version applicationVersion,
                    core::types::Version formatVersion, std::string description,
                    std::string author);

    std::string name_;
    WallClockTime createdAt_{};
    WallClockTime modifiedAt_{};
    core::types::Version applicationVersion_{};
    core::types::Version formatVersion_{};
    std::string description_;
    std::string author_;
};

} // namespace keymist::project
