#pragma once

#include "configuration/ConfigurationService.h"
#include "keymist/core/errors/Result.h"

#include <cstddef>
#include <string>

namespace keymist::configuration
{

// An editable copy of the user-facing application settings.
//
// The draft never writes to disk on its own. Widgets change the draft, the
// dialog asks it whether anything is dirty or invalid, and Apply/OK calls
// apply(). Cancel simply drops the draft. This keeps widget code free of
// persistence details and makes the dialog behavior testable without a GUI.
class SettingsDraft final
{
public:
    explicit SettingsDraft(const ConfigurationService &service) noexcept;

    [[nodiscard]] const ApplicationSettingsValues &values() const noexcept;
    [[nodiscard]] bool restoreWindowGeometry() const noexcept;
    [[nodiscard]] int recentProjectsLimit() const noexcept;
    [[nodiscard]] bool clearRecentProjects() const noexcept;
    [[nodiscard]] std::size_t recentProjectsCount() const noexcept;
    [[nodiscard]] bool isReadOnly() const noexcept;

    void setRestoreWindowGeometry(bool value) noexcept;
    void setRecentProjectsLimit(int value) noexcept;

    // Requests that the stored recent-projects list be cleared when the draft
    // is applied. The request is ignored when the list is already empty.
    void setClearRecentProjects(bool value) noexcept;

    [[nodiscard]] bool isDirty() const noexcept;
    [[nodiscard]] bool isValid() const noexcept;

    // Empty when the draft is valid. The text is suitable for inline feedback.
    [[nodiscard]] std::string validationError() const;

    // Replaces the draft with the documented defaults. Nothing is persisted
    // until apply() succeeds.
    void resetToDefaults() noexcept;

    // Discards draft changes and returns to the values captured at construction
    // or at the last successful apply().
    void revert() noexcept;

    // Validates and persists the draft through the configuration service. On
    // success the draft becomes the new clean baseline. On failure the service
    // keeps its previous values and the draft stays dirty.
    [[nodiscard]] core::errors::Result<void>
    apply(ConfigurationService &service);

private:
    ApplicationSettingsValues baseline_;
    ApplicationSettingsValues values_;
    std::size_t recentProjectsCount_ = 0;
    bool clearRecentProjects_ = false;
    bool baselineClearRecentProjects_ = false;
    bool readOnly_ = false;
};

} // namespace keymist::configuration
