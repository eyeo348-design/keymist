#include "keymist/application/SettingsDraft.h"

#include "keymist/core/errors/Error.h"

namespace keymist::application
{

SettingsDraft::SettingsDraft(const ApplicationSettingsGateway &settings) noexcept
    : baseline_{settings.restoreWindowGeometry(),
                settings.recentProjectsLimit()},
      values_(baseline_), recentProjectsCount_(settings.recentProjectsCount()),
      readOnly_(settings.isReadOnly())
{
}

const ApplicationSettingsValues &SettingsDraft::values() const noexcept
{
    return values_;
}

bool SettingsDraft::restoreWindowGeometry() const noexcept
{
    return values_.restoreWindowGeometry;
}

int SettingsDraft::recentProjectsLimit() const noexcept
{
    return values_.recentProjectsLimit;
}

bool SettingsDraft::clearRecentProjects() const noexcept
{
    return clearRecentProjects_;
}

std::size_t SettingsDraft::recentProjectsCount() const noexcept
{
    return recentProjectsCount_;
}

bool SettingsDraft::isReadOnly() const noexcept
{
    return readOnly_;
}

void SettingsDraft::setRestoreWindowGeometry(bool value) noexcept
{
    values_.restoreWindowGeometry = value;
}

void SettingsDraft::setRecentProjectsLimit(int value) noexcept
{
    values_.recentProjectsLimit = value;
}

void SettingsDraft::setClearRecentProjects(bool value) noexcept
{
    clearRecentProjects_ = value && recentProjectsCount_ > 0;
}

bool SettingsDraft::isDirty() const noexcept
{
    return values_ != baseline_ ||
           clearRecentProjects_ != baselineClearRecentProjects_;
}

bool SettingsDraft::isValid() const noexcept
{
    return validationError().empty();
}

std::string SettingsDraft::validationError() const
{
    if (values_.recentProjectsLimit < kMinRecentProjectsLimit)
    {
        return "Recent projects must be at least " +
               std::to_string(kMinRecentProjectsLimit) + ".";
    }

    if (values_.recentProjectsLimit > kMaxRecentProjectsLimit)
    {
        return "Recent projects cannot exceed " +
               std::to_string(kMaxRecentProjectsLimit) + ".";
    }

    return {};
}

void SettingsDraft::resetToDefaults() noexcept
{
    values_ = ApplicationSettingsValues{};
    clearRecentProjects_ = false;
}

void SettingsDraft::revert() noexcept
{
    values_ = baseline_;
    clearRecentProjects_ = baselineClearRecentProjects_;
}

core::errors::Result<void>
SettingsDraft::apply(ApplicationSettingsGateway &settings)
{
    if (!isValid())
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                    core::errors::ErrorCategory::Configuration,
                                    validationError())
                .withModule("settings"));
    }

    if (!isDirty())
    {
        return core::errors::Result<void>::success();
    }

    if (readOnly_ || settings.isReadOnly())
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::FileAccessDenied,
                core::errors::ErrorCategory::Configuration,
                "Application settings are read-only")
                .withModule("settings"));
    }

    const bool clear = clearRecentProjects_;
    const auto applied = settings.applySettings(values_, clear);

    if (!applied)
    {
        return applied;
    }

    baseline_ = values_;
    baselineClearRecentProjects_ = false;
    clearRecentProjects_ = false;

    if (clear)
    {
        recentProjectsCount_ = 0;
    }
    else if (recentProjectsCount_ >
             static_cast<std::size_t>(values_.recentProjectsLimit))
    {
        recentProjectsCount_ =
            static_cast<std::size_t>(values_.recentProjectsLimit);
    }

    return core::errors::Result<void>::success();
}

} // namespace keymist::application
