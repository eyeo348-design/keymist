#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/project/ProjectTypes.h"

#include <optional>
#include <string>

namespace keymist::project
{

// A folder in the project media browser. Media assets belong to exactly one bin;
// nested bins form a tree with exactly one root bin owned by the project.
//
// Bin names are labels, not identities. Duplicate names are allowed. The bin
// stores only its parent link; asset membership is stored on each MediaAsset so
// an asset cannot silently belong to two bins.
//
// The default value is invalid. Use create().
class MediaBin final
{
public:
    MediaBin() = default;

    [[nodiscard]] static core::errors::Result<MediaBin>
    create(core::types::MediaBinId id, std::string name,
           std::optional<core::types::MediaBinId> parentId);

    [[nodiscard]] static core::errors::Result<MediaBin>
    create(std::string name, std::optional<core::types::MediaBinId> parentId);

    [[nodiscard]] const core::types::MediaBinId &id() const noexcept
    {
        return id_;
    }

    [[nodiscard]] const std::string &name() const noexcept
    {
        return name_;
    }

    [[nodiscard]] const std::optional<core::types::MediaBinId> &
    parentId() const noexcept
    {
        return parentId_;
    }

    [[nodiscard]] bool isRoot() const noexcept
    {
        return !parentId_.has_value();
    }

    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] core::errors::Result<MediaBin>
    withName(std::string name) const;

    [[nodiscard]] core::errors::Result<MediaBin>
    withParent(std::optional<core::types::MediaBinId> parentId) const;

    friend bool operator==(const MediaBin &lhs, const MediaBin &rhs) = default;

private:
    MediaBin(core::types::MediaBinId id, std::string name,
             std::optional<core::types::MediaBinId> parentId);

    core::types::MediaBinId id_{};
    std::string name_;
    std::optional<core::types::MediaBinId> parentId_;
};

} // namespace keymist::project
