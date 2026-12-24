#pragma once

#include "keymist/core/errors/Result.h"

#include <cstddef>

namespace keymist::application
{

// Current on-disk schema version. Increment this when the meaning or encoding
// of an existing setting changes, and add a matching step in the
// infrastructure settings service's migrate().
inline constexpr int kCurrentSchemaVersion = 1;

inline constexpr int kDefaultRecentProjectsLimit = 10;
inline constexpr int kMinRecentProjectsLimit = 1;
inline constexpr int kMaxRecentProjectsLimit = 50;

inline constexpr bool kDefaultRestoreWindowGeometry = true;

// A complete snapshot of the settings a user can edit in the application
// settings dialog. Internal schema state and the opaque window-geometry payload
// are deliberately excluded.
struct ApplicationSettingsValues
{
    bool restoreWindowGeometry = kDefaultRestoreWindowGeometry;
    int recentProjectsLimit = kDefaultRecentProjectsLimit;

    [[nodiscard]] bool
    operator==(const ApplicationSettingsValues &) const noexcept = default;
};

// Qt-independent contract between application-layer settings workflows and the
// infrastructure that persists them.
//
// The interface owns no storage and performs no validation of its own beyond
// what the implementing service documents. Implementations must keep a failed
// apply() transactional: the stored values remain unchanged and the error is
// returned to the caller. applySettings() is called on the owning/GUI thread;
// implementations are not required to be thread-safe.
class ApplicationSettingsGateway
{
public:
    virtual ~ApplicationSettingsGateway() = default;

    [[nodiscard]] virtual bool restoreWindowGeometry() const noexcept = 0;
    [[nodiscard]] virtual int recentProjectsLimit() const noexcept = 0;
    [[nodiscard]] virtual std::size_t recentProjectsCount() const noexcept = 0;
    [[nodiscard]] virtual bool isReadOnly() const noexcept = 0;

    [[nodiscard]] virtual core::errors::Result<void>
    applySettings(const ApplicationSettingsValues &values,
                  bool clearRecentProjects) = 0;
};

} // namespace keymist::application
