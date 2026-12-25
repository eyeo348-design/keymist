#include "configuration/ConfigurationService.h"

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorHandler.h"
#include "keymist/core/logging/Logger.h"

#include <QByteArray>
#include <QMetaType>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <algorithm>
#include <cstddef>
#include <exception>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

namespace keymist::configuration
{

// Private storage adapter. Keeping QSettings behind this nested type means the
// public ConfigurationService header does not mention or include any Qt type.
struct ConfigurationService::SettingsBackend
{
    explicit SettingsBackend(const QString &path)
        : settings(std::make_unique<QSettings>(path, QSettings::IniFormat))
    {
    }

    std::unique_ptr<QSettings> settings;
};

namespace
{

constexpr auto kSchemaVersionKey = "meta/schemaVersion";
constexpr auto kMainWindowGeometryKey = "ui/mainWindowGeometry";
constexpr auto kWorkspaceLayoutKey = "ui/workspaceLayout";
constexpr auto kWorkspaceLayoutVersionKey = "ui/workspaceLayoutVersion";
constexpr auto kRestoreWindowGeometryKey = "ui/restoreWindowGeometry";
constexpr auto kRecentProjectsKey = "project/recentProjects";
constexpr auto kRecentProjectsLimitKey = "project/recentProjectsLimit";

QString toQString(const std::filesystem::path &path)
{
#if defined(_WIN32)
    return QString::fromStdWString(path.wstring());
#else
    return QString::fromStdString(path.string());
#endif
}

std::filesystem::path fromQString(const QString &value)
{
#if defined(_WIN32)
    return std::filesystem::path(value.toStdWString());
#else
    return std::filesystem::path(value.toStdString());
#endif
}

std::string toUtf8String(const QString &value)
{
    const QByteArray utf8 = value.toUtf8();
    return std::string(utf8.constData(),
                       static_cast<std::size_t>(utf8.size()));
}

std::string statusToString(QSettings::Status status)
{
    switch (status)
    {
    case QSettings::NoError:
        return "NoError";
    case QSettings::AccessError:
        return "AccessError";
    case QSettings::FormatError:
        return "FormatError";
    }

    return "UnknownStatus";
}

core::errors::Result<void>
configurationError(core::errors::ErrorCode code, std::string message,
                   std::string detail)
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(code, core::errors::ErrorCategory::Configuration,
                                std::move(message))
            .withModule("configuration")
            .withDetail(std::move(detail)));
}

bool pathsEquivalent(const std::filesystem::path &left,
                     const std::filesystem::path &right)
{
#if defined(_WIN32)
    // Windows paths are case-insensitive. Comparing the QString forms avoids
    // locale-dependent narrowing and keeps non-ASCII paths intact.
    return QString::compare(toQString(left), toQString(right),
                            Qt::CaseInsensitive) == 0;
#else
    return left == right;
#endif
}

bool parseBoolValue(const QVariant &value, bool fallback, bool &parsed)
{
    const int type = value.metaType().id();

    if (type == QMetaType::Bool)
    {
        parsed = true;
        return value.toBool();
    }

    if (type == QMetaType::Int || type == QMetaType::UInt ||
        type == QMetaType::LongLong || type == QMetaType::ULongLong)
    {
        bool numberParsed = false;
        const qlonglong number = value.toLongLong(&numberParsed);

        if (numberParsed && (number == 0 || number == 1))
        {
            parsed = true;
            return number != 0;
        }

        parsed = false;
        return fallback;
    }

    if (type == QMetaType::QString)
    {
        const QString text = value.toString().trimmed().toLower();

        if (text == QStringLiteral("true") || text == QStringLiteral("1"))
        {
            parsed = true;
            return true;
        }

        if (text == QStringLiteral("false") || text == QStringLiteral("0"))
        {
            parsed = true;
            return false;
        }
    }

    parsed = false;
    return fallback;
}

} // namespace

ConfigurationService::ConfigurationService(std::filesystem::path settingsFile)
    : settingsFile_(std::move(settingsFile))
{
}

ConfigurationService::~ConfigurationService() = default;

core::errors::Result<void> ConfigurationService::load()
{
    resetToDefaults();

    if (settingsFile_.empty())
    {
        readOnly_ = true;
        return configurationError(core::errors::ErrorCode::ResourceUnavailable,
                                  "No application settings file is configured",
                                  {});
    }

    const std::filesystem::path directory = settingsFile_.parent_path();

    if (!directory.empty())
    {
        std::error_code error;
        std::filesystem::create_directories(directory, error);

        if (error)
        {
            readOnly_ = true;
            return configurationError(
                core::errors::ErrorCode::FileWriteFailed,
                "Cannot create the application settings directory",
                directory.string() + ": " + error.message());
        }
    }

    try
    {
        backend_ = std::make_unique<SettingsBackend>(toQString(settingsFile_));

        // Force the file to be parsed before status() is inspected. A missing
        // file is not an error; QSettings simply reports no keys.
        (void)backend_->settings->allKeys();

        if (backend_->settings->status() != QSettings::NoError)
        {
            readOnly_ = true;
            return configurationError(
                core::errors::ErrorCode::FileReadFailed,
                "Cannot read the application settings file",
                settingsFile_.string() + ": " +
                    statusToString(backend_->settings->status()));
        }

        const QVariant versionValue =
            backend_->settings->value(QString::fromLatin1(kSchemaVersionKey));

        if (!versionValue.isValid())
        {
            // First launch, or a file that predates schema versioning. The
            // defaults are already in place; persist the current version on the
            // next save.
            schemaVersion_ = kCurrentSchemaVersion;
            dirty_ = true;
        }
        else
        {
            bool parsed = false;
            const int storedVersion = versionValue.toInt(&parsed);

            if (!parsed || storedVersion < 0)
            {
                KEYMIST_LOG_WARN(
                    "Invalid application settings schema version '{}'; using {}",
                    toUtf8String(versionValue.toString()),
                    kCurrentSchemaVersion);
                schemaVersion_ = kCurrentSchemaVersion;
                dirty_ = true;
            }
            else if (storedVersion > kCurrentSchemaVersion)
            {
                // A newer Keymist wrote this file. Read what is understood, but
                // never write it back and downgrade the schema or unknown keys.
                schemaVersion_ = storedVersion;
                readOnly_ = true;
                KEYMIST_LOG_WARN(
                    "Application settings schema version {} is newer than the "
                    "supported version {}; settings are read-only",
                    storedVersion, kCurrentSchemaVersion);
            }
            else
            {
                schemaVersion_ = storedVersion;

                if (storedVersion < kCurrentSchemaVersion)
                {
                    const auto migrated = migrate(storedVersion);

                    if (!migrated)
                    {
                        return migrated;
                    }
                }
            }
        }

        const QVariant geometryValue =
            backend_->settings->value(QString::fromLatin1(kMainWindowGeometryKey));

        if (geometryValue.isValid())
        {
            if (geometryValue.metaType().id() == QMetaType::QByteArray)
            {
                const QByteArray bytes = geometryValue.toByteArray();

                if (bytes.isEmpty())
                {
                    mainWindowGeometry_.clear();
                }
                else
                {
                    mainWindowGeometry_.assign(
                        bytes.constData(),
                        static_cast<std::size_t>(bytes.size()));
                }
            }
            else
            {
                KEYMIST_LOG_WARN(
                    "Ignoring invalid main window geometry in application "
                    "settings");
                dirty_ = true;
            }
        }

        bool workspaceLayoutInvalid = false;
        std::string workspaceLayoutBytes;
        int workspaceLayoutVersion = 0;

        const QVariant layoutValue =
            backend_->settings->value(QString::fromLatin1(kWorkspaceLayoutKey));

        if (layoutValue.isValid())
        {
            if (layoutValue.metaType().id() == QMetaType::QByteArray)
            {
                const QByteArray bytes = layoutValue.toByteArray();

                if (!bytes.isEmpty())
                {
                    workspaceLayoutBytes.assign(
                        bytes.constData(),
                        static_cast<std::size_t>(bytes.size()));
                }
                else
                {
                    workspaceLayoutInvalid = true;
                }
            }
            else
            {
                workspaceLayoutInvalid = true;
            }
        }

        const QVariant layoutVersionValue = backend_->settings->value(
            QString::fromLatin1(kWorkspaceLayoutVersionKey));

        if (layoutVersionValue.isValid())
        {
            bool parsed = false;
            const int parsedVersion = layoutVersionValue.toInt(&parsed);

            if (!parsed || parsedVersion <= 0)
            {
                workspaceLayoutInvalid = true;
            }
            else
            {
                workspaceLayoutVersion = parsedVersion;
            }
        }

        const bool layoutPresent = !workspaceLayoutBytes.empty();
        const bool versionPresent = workspaceLayoutVersion != 0;

        if (workspaceLayoutInvalid || layoutPresent != versionPresent)
        {
            if (layoutValue.isValid() || layoutVersionValue.isValid())
            {
                KEYMIST_LOG_WARN(
                    "Ignoring invalid workspace layout in application "
                    "settings");
                dirty_ = true;
            }

            workspaceLayout_.clear();
            workspaceLayoutVersion_ = 0;
        }
        else
        {
            workspaceLayout_ = std::move(workspaceLayoutBytes);
            workspaceLayoutVersion_ = workspaceLayoutVersion;
        }

        const QVariant restoreValue =
            backend_->settings->value(QString::fromLatin1(kRestoreWindowGeometryKey));

        if (restoreValue.isValid())
        {
            bool parsed = false;
            const bool restore = parseBoolValue(
                restoreValue, kDefaultRestoreWindowGeometry, parsed);

            if (!parsed)
            {
                KEYMIST_LOG_WARN(
                    "Invalid restore-window-geometry value '{}'; using {}",
                    toUtf8String(restoreValue.toString()),
                    kDefaultRestoreWindowGeometry);
                restoreWindowGeometry_ = kDefaultRestoreWindowGeometry;
                dirty_ = true;
            }
            else
            {
                restoreWindowGeometry_ = restore;
            }
        }

        const QVariant limitValue =
            backend_->settings->value(QString::fromLatin1(kRecentProjectsLimitKey));

        if (limitValue.isValid())
        {
            bool parsed = false;
            const int parsedLimit = limitValue.toInt(&parsed);

            if (!parsed)
            {
                KEYMIST_LOG_WARN(
                    "Invalid recent projects limit '{}'; using {}",
                    toUtf8String(limitValue.toString()),
                    kDefaultRecentProjectsLimit);
                recentProjectsLimit_ = kDefaultRecentProjectsLimit;
                dirty_ = true;
            }
            else
            {
                int limit = parsedLimit;

                if (limit < kMinRecentProjectsLimit)
                {
                    limit = kMinRecentProjectsLimit;
                    dirty_ = true;
                }
                else if (limit > kMaxRecentProjectsLimit)
                {
                    limit = kMaxRecentProjectsLimit;
                    dirty_ = true;
                }

                if (limit != parsedLimit)
                {
                    KEYMIST_LOG_WARN(
                        "Recent projects limit {} is outside the supported "
                        "range; using {}",
                        parsedLimit, limit);
                }

                recentProjectsLimit_ = limit;
            }
        }

        const QVariant recentValue =
            backend_->settings->value(QString::fromLatin1(kRecentProjectsKey));

        if (recentValue.isValid())
        {
            QStringList entries;
            const int type = recentValue.metaType().id();

            if (type == QMetaType::QStringList)
            {
                entries = recentValue.toStringList();
            }
            else if (type == QMetaType::QString)
            {
                entries.append(recentValue.toString());
            }
            else
            {
                KEYMIST_LOG_WARN(
                    "Ignoring invalid recent projects list in application "
                    "settings");
                dirty_ = true;
            }

            for (const QString &entry : entries)
            {
                const QString trimmed = entry.trimmed();

                if (trimmed.isEmpty())
                {
                    dirty_ = true;
                    continue;
                }

                const std::filesystem::path path = fromQString(trimmed);

                if (path.empty() || !path.is_absolute())
                {
                    KEYMIST_LOG_WARN(
                        "Ignoring invalid recent project path '{}'",
                        toUtf8String(trimmed));
                    dirty_ = true;
                    continue;
                }

                const std::filesystem::path normalized = normalizePath(path);

                if (normalized.empty())
                {
                    KEYMIST_LOG_WARN(
                        "Ignoring invalid recent project path '{}'",
                        toUtf8String(trimmed));
                    dirty_ = true;
                    continue;
                }

                const bool duplicate =
                    std::any_of(recentProjects_.begin(), recentProjects_.end(),
                                [&normalized](const std::filesystem::path &item) {
                                    return pathsEquivalent(item, normalized);
                                });

                if (duplicate)
                {
                    dirty_ = true;
                    continue;
                }

                recentProjects_.push_back(normalized);
            }
        }

        if (recentProjects_.size() >
            static_cast<std::size_t>(recentProjectsLimit_))
        {
            truncateRecentProjects();
        }

        if (backend_->settings->status() != QSettings::NoError)
        {
            readOnly_ = true;
            return configurationError(
                core::errors::ErrorCode::FileReadFailed,
                "Cannot read the application settings file",
                settingsFile_.string() + ": " +
                    statusToString(backend_->settings->status()));
        }
    }
    catch (...)
    {
        readOnly_ = true;
        return core::errors::Result<void>::failure(
            core::errors::fromException(std::current_exception())
                .withModule("configuration"));
    }

    loaded_ = true;
    return core::errors::Result<void>::success();
}

core::errors::Result<void> ConfigurationService::save()
{
    if (!loaded_)
    {
        return configurationError(
            core::errors::ErrorCode::InternalFailure,
            "Cannot save application settings before they are loaded", {});
    }

    if (readOnly_ || !dirty_)
    {
        return core::errors::Result<void>::success();
    }

    if (!backend_ || !backend_->settings)
    {
        return configurationError(
            core::errors::ErrorCode::InternalFailure,
            "The application settings backend is unavailable", {});
    }

    const std::filesystem::path directory = settingsFile_.parent_path();

    if (!directory.empty())
    {
        std::error_code error;
        std::filesystem::create_directories(directory, error);

        if (error)
        {
            return configurationError(
                core::errors::ErrorCode::FileWriteFailed,
                "Cannot create the application settings directory",
                directory.string() + ": " + error.message());
        }
    }

    try
    {
        backend_->settings->setValue(QString::fromLatin1(kSchemaVersionKey),
                            schemaVersion_);
        backend_->settings->setValue(QString::fromLatin1(kRecentProjectsLimitKey),
                            recentProjectsLimit_);
        backend_->settings->setValue(QString::fromLatin1(kRestoreWindowGeometryKey),
                            restoreWindowGeometry_);

        if (mainWindowGeometry_.empty())
        {
            backend_->settings->remove(QString::fromLatin1(kMainWindowGeometryKey));
        }
        else
        {
            backend_->settings->setValue(
                QString::fromLatin1(kMainWindowGeometryKey),
                QByteArray(mainWindowGeometry_.data(),
                           static_cast<qsizetype>(mainWindowGeometry_.size())));
        }

        if (workspaceLayout_.empty() || workspaceLayoutVersion_ <= 0)
        {
            backend_->settings->remove(QString::fromLatin1(kWorkspaceLayoutKey));
            backend_->settings->remove(
                QString::fromLatin1(kWorkspaceLayoutVersionKey));
        }
        else
        {
            backend_->settings->setValue(
                QString::fromLatin1(kWorkspaceLayoutKey),
                QByteArray(workspaceLayout_.data(),
                           static_cast<qsizetype>(workspaceLayout_.size())));
            backend_->settings->setValue(
                QString::fromLatin1(kWorkspaceLayoutVersionKey),
                workspaceLayoutVersion_);
        }

        if (recentProjects_.empty())
        {
            backend_->settings->remove(QString::fromLatin1(kRecentProjectsKey));
        }
        else
        {
            QStringList entries;

            for (const std::filesystem::path &path : recentProjects_)
            {
                entries.append(toQString(path));
            }

            backend_->settings->setValue(QString::fromLatin1(kRecentProjectsKey),
                                entries);
        }

        backend_->settings->sync();
    }
    catch (...)
    {
        return core::errors::Result<void>::failure(
            core::errors::fromException(std::current_exception())
                .withModule("configuration"));
    }

    if (backend_->settings->status() != QSettings::NoError)
    {
        return configurationError(
            core::errors::ErrorCode::FileWriteFailed,
            "Cannot write the application settings file",
            settingsFile_.string() + ": " +
                statusToString(backend_->settings->status()));
    }

    dirty_ = false;
    return core::errors::Result<void>::success();
}

bool ConfigurationService::isLoaded() const noexcept
{
    return loaded_;
}

bool ConfigurationService::isReadOnly() const noexcept
{
    return readOnly_;
}

bool ConfigurationService::hasPendingChanges() const noexcept
{
    return dirty_;
}

int ConfigurationService::schemaVersion() const noexcept
{
    return schemaVersion_;
}

const std::filesystem::path &ConfigurationService::settingsFile() const noexcept
{
    return settingsFile_;
}

const std::string &ConfigurationService::mainWindowGeometry() const noexcept
{
    return mainWindowGeometry_;
}

void ConfigurationService::setMainWindowGeometry(std::string geometry)
{
    if (mainWindowGeometry_ == geometry)
    {
        return;
    }

    mainWindowGeometry_ = std::move(geometry);
    dirty_ = true;
}

bool ConfigurationService::hasWorkspaceLayout() const noexcept
{
    return !workspaceLayout_.empty() && workspaceLayoutVersion_ > 0;
}

const std::string &ConfigurationService::workspaceLayout() const noexcept
{
    return workspaceLayout_;
}

int ConfigurationService::workspaceLayoutVersion() const noexcept
{
    return workspaceLayoutVersion_;
}

bool ConfigurationService::setWorkspaceLayout(std::string layout, int version)
{
    if (layout.empty())
    {
        if (workspaceLayout_.empty() && workspaceLayoutVersion_ == 0)
        {
            return true;
        }

        workspaceLayout_.clear();
        workspaceLayoutVersion_ = 0;
        dirty_ = true;
        return true;
    }

    if (version <= 0)
    {
        return false;
    }

    if (workspaceLayout_ == layout && workspaceLayoutVersion_ == version)
    {
        return true;
    }

    workspaceLayout_ = std::move(layout);
    workspaceLayoutVersion_ = version;
    dirty_ = true;
    return true;
}

bool ConfigurationService::restoreWindowGeometry() const noexcept
{
    return restoreWindowGeometry_;
}

const std::vector<std::filesystem::path> &
ConfigurationService::recentProjects() const noexcept
{
    return recentProjects_;
}

int ConfigurationService::recentProjectsLimit() const noexcept
{
    return recentProjectsLimit_;
}

std::size_t ConfigurationService::recentProjectsCount() const noexcept
{
    return recentProjects_.size();
}

void ConfigurationService::setRecentProjectsLimit(int limit)
{
    int sanitized = limit;

    if (sanitized < kMinRecentProjectsLimit)
    {
        sanitized = kMinRecentProjectsLimit;
    }
    else if (sanitized > kMaxRecentProjectsLimit)
    {
        sanitized = kMaxRecentProjectsLimit;
    }

    if (sanitized != limit)
    {
        KEYMIST_LOG_WARN(
            "Recent projects limit {} is outside the supported range; using {}",
            limit, sanitized);
    }

    if (sanitized == recentProjectsLimit_)
    {
        return;
    }

    recentProjectsLimit_ = sanitized;
    truncateRecentProjects();
    dirty_ = true;
}

core::errors::Result<void>
ConfigurationService::applySettings(const ApplicationSettingsValues &values,
                                    bool clearRecentProjects)
{
    if (!loaded_)
    {
        return configurationError(
            core::errors::ErrorCode::InternalFailure,
            "Cannot apply application settings before they are loaded", {});
    }

    if (readOnly_)
    {
        return configurationError(
            core::errors::ErrorCode::FileAccessDenied,
            "Application settings are read-only", settingsFile_.string());
    }

    if (values.recentProjectsLimit < kMinRecentProjectsLimit ||
        values.recentProjectsLimit > kMaxRecentProjectsLimit)
    {
        return configurationError(
            core::errors::ErrorCode::InvalidArgument,
            "Recent projects limit is outside the supported range",
            std::to_string(values.recentProjectsLimit) + " is not in [" +
                std::to_string(kMinRecentProjectsLimit) + ", " +
                std::to_string(kMaxRecentProjectsLimit) + "]");
    }

    const bool restoreChanged =
        values.restoreWindowGeometry != restoreWindowGeometry_;
    const bool limitChanged =
        values.recentProjectsLimit != recentProjectsLimit_;
    const bool clearChanged = clearRecentProjects && !recentProjects_.empty();

    if (!restoreChanged && !limitChanged && !clearChanged)
    {
        return core::errors::Result<void>::success();
    }

    const bool previousRestore = restoreWindowGeometry_;
    const int previousLimit = recentProjectsLimit_;
    const auto previousProjects = recentProjects_;
    const bool previousDirty = dirty_;

    restoreWindowGeometry_ = values.restoreWindowGeometry;
    recentProjectsLimit_ = values.recentProjectsLimit;

    if (limitChanged)
    {
        truncateRecentProjects();
    }

    if (clearChanged)
    {
        recentProjects_.clear();
    }

    dirty_ = true;

    const auto saved = save();

    if (!saved)
    {
        // The disk state is authoritative. Restore the in-memory snapshot so a
        // failed apply behaves like a cancelled one.
        restoreWindowGeometry_ = previousRestore;
        recentProjectsLimit_ = previousLimit;
        recentProjects_ = previousProjects;
        dirty_ = previousDirty;

        // QSettings may cache values that were set before the failed sync.
        // Recreate the backend from disk so a later save cannot persist an
        // apply that already reported failure.
        try
        {
            backend_ = std::make_unique<SettingsBackend>(toQString(settingsFile_));
            (void)backend_->settings->allKeys();
        }
        catch (...)
        {
            backend_.reset();
        }

        return saved;
    }

    return core::errors::Result<void>::success();
}

bool ConfigurationService::addRecentProject(
    const std::filesystem::path &path)
{
    const std::filesystem::path normalized = normalizePath(path);

    if (normalized.empty())
    {
        KEYMIST_LOG_WARN("Ignoring empty or invalid recent project path");
        return false;
    }

    if (!recentProjects_.empty() &&
        pathsEquivalent(recentProjects_.front(), normalized))
    {
        return false;
    }

    recentProjects_.erase(
        std::remove_if(recentProjects_.begin(), recentProjects_.end(),
                       [&normalized](const std::filesystem::path &item) {
                           return pathsEquivalent(item, normalized);
                       }),
        recentProjects_.end());

    recentProjects_.insert(recentProjects_.begin(), normalized);
    truncateRecentProjects();
    dirty_ = true;
    return true;
}

bool ConfigurationService::removeRecentProject(
    const std::filesystem::path &path)
{
    const std::filesystem::path normalized = normalizePath(path);

    if (normalized.empty())
    {
        return false;
    }

    const auto match =
        std::find_if(recentProjects_.begin(), recentProjects_.end(),
                     [&normalized](const std::filesystem::path &item) {
                         return pathsEquivalent(item, normalized);
                     });

    if (match == recentProjects_.end())
    {
        return false;
    }

    recentProjects_.erase(match);
    dirty_ = true;
    return true;
}

bool ConfigurationService::clearRecentProjects()
{
    if (recentProjects_.empty())
    {
        return false;
    }

    recentProjects_.clear();
    dirty_ = true;
    return true;
}

core::errors::Result<void> ConfigurationService::migrate(int fromVersion)
{
    KEYMIST_LOG_INFO(
        "Migrating application settings from schema version {} to {}",
        fromVersion, kCurrentSchemaVersion);

    for (int version = fromVersion; version < kCurrentSchemaVersion; ++version)
    {
        switch (version)
        {
        case 0:
            // Version 0 is the implicit layout used before the schema version
            // key existed. No stored value needs to change.
            break;
        default:
            readOnly_ = true;
            return configurationError(
                core::errors::ErrorCode::InternalFailure,
                "No migration is defined for application settings schema "
                "version " +
                    std::to_string(version),
                {});
        }
    }

    schemaVersion_ = kCurrentSchemaVersion;
    dirty_ = true;
    return core::errors::Result<void>::success();
}

void ConfigurationService::resetToDefaults()
{
    backend_.reset();
    schemaVersion_ = kCurrentSchemaVersion;
    mainWindowGeometry_.clear();
    workspaceLayout_.clear();
    workspaceLayoutVersion_ = 0;
    recentProjects_.clear();
    recentProjectsLimit_ = kDefaultRecentProjectsLimit;
    restoreWindowGeometry_ = kDefaultRestoreWindowGeometry;
    loaded_ = false;
    readOnly_ = false;
    dirty_ = false;
}

void ConfigurationService::truncateRecentProjects()
{
    const std::size_t limit = static_cast<std::size_t>(recentProjectsLimit_);

    if (recentProjects_.size() <= limit)
    {
        return;
    }

    recentProjects_.resize(limit);
    dirty_ = true;
}

std::filesystem::path
ConfigurationService::normalizePath(const std::filesystem::path &path)
{
    if (path.empty())
    {
        return {};
    }

    std::error_code error;
    const std::filesystem::path absolute = std::filesystem::absolute(path, error);

    if (error)
    {
        return {};
    }

    return absolute.lexically_normal();
}

std::filesystem::path configurationFilePath(const ApplicationPaths &paths)
{
    if (paths.configDirectory.empty())
    {
        return {};
    }

    return paths.configDirectory / "keymist.ini";
}

} // namespace keymist::configuration
