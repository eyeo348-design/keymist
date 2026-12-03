#include "configuration/ConfigurationService.h"

#include "application/ApplicationLifecycle.h"
#include "TemporaryDirectory.h"

#include "keymist/core/logging/LogConfig.h"
#include "keymist/core/logging/Logger.h"

#include <gtest/gtest.h>

#include <QByteArray>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace
{

using keymist::configuration::ConfigurationService;
using keymist::configuration::configurationFilePath;
using keymist::configuration::kCurrentSchemaVersion;
using keymist::configuration::kDefaultRecentProjectsLimit;
using keymist::configuration::kDefaultRestoreWindowGeometry;
using keymist::configuration::kMaxRecentProjectsLimit;
using keymist::configuration::kMinRecentProjectsLimit;
using keymist::core::errors::Result;
using keymist::core::logging::LogConfig;
using keymist::core::logging::Logger;
using keymist::test::TemporaryDirectory;
using keymist::ApplicationLifecycle;

QString toQString(const std::filesystem::path &path)
{
#if defined(_WIN32)
    return QString::fromStdWString(path.wstring());
#else
    return QString::fromStdString(path.string());
#endif
}

using Setting = std::pair<QString, QVariant>;

void writeSettings(const std::filesystem::path &path,
                   const std::vector<Setting> &values)
{
    QSettings settings(toQString(path), QSettings::IniFormat);

    for (const auto &[key, value] : values)
    {
        settings.setValue(key, value);
    }

    settings.sync();
}

QVariant readSetting(const std::filesystem::path &path, const QString &key)
{
    QSettings settings(toQString(path), QSettings::IniFormat);
    return settings.value(key);
}

class ConfigurationServiceTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        LogConfig config;
        config.consoleEnabled = false;
        config.fileEnabled = false;
        config.colorsEnabled = false;
        (void)Logger::instance().initialize(config);
    }

    void TearDown() override
    {
        Logger::instance().shutdown();
    }

    [[nodiscard]] std::filesystem::path settingsPath() const
    {
        return directory_.path() / "keymist.ini";
    }

    TemporaryDirectory directory_;
};

TEST_F(ConfigurationServiceTests, UsesDefaultsWhenFileDoesNotExist)
{
    ConfigurationService service(settingsPath());

    const auto loaded = service.load();

    ASSERT_TRUE(loaded);
    EXPECT_TRUE(service.isLoaded());
    EXPECT_FALSE(service.isReadOnly());
    EXPECT_EQ(service.schemaVersion(), kCurrentSchemaVersion);
    EXPECT_EQ(service.recentProjectsLimit(), kDefaultRecentProjectsLimit);
    EXPECT_EQ(service.restoreWindowGeometry(), kDefaultRestoreWindowGeometry);
    EXPECT_TRUE(service.recentProjects().empty());
    EXPECT_TRUE(service.mainWindowGeometry().isEmpty());

    // The first launch has to persist the schema version.
    EXPECT_TRUE(service.hasPendingChanges());
    EXPECT_FALSE(std::filesystem::exists(settingsPath()));
}

TEST_F(ConfigurationServiceTests, PersistsSettingsAcrossReconstruction)
{
    const QByteArray geometry = QByteArrayLiteral("window-geometry");
    const std::filesystem::path first = directory_.path() / "first.kmp";
    const std::filesystem::path second = directory_.path() / "second.kmp";

    {
        ConfigurationService service(settingsPath());

        ASSERT_TRUE(service.load());
        ASSERT_TRUE(service.applySettings(
            {false, 5}, false));
        service.setMainWindowGeometry(geometry);
        ASSERT_TRUE(service.addRecentProject(first));
        ASSERT_TRUE(service.addRecentProject(second));
        ASSERT_TRUE(service.save());
        EXPECT_FALSE(service.hasPendingChanges());
    }

    ASSERT_TRUE(std::filesystem::exists(settingsPath()));

    ConfigurationService restored(settingsPath());
    ASSERT_TRUE(restored.load());

    EXPECT_EQ(restored.schemaVersion(), kCurrentSchemaVersion);
    EXPECT_EQ(restored.recentProjectsLimit(), 5);
    EXPECT_FALSE(restored.restoreWindowGeometry());
    EXPECT_EQ(restored.mainWindowGeometry().toStdString(),
              geometry.toStdString());
    ASSERT_EQ(restored.recentProjects().size(), std::size_t{2});
    EXPECT_EQ(restored.recentProjects()[0].string(), second.string());
    EXPECT_EQ(restored.recentProjects()[1].string(), first.string());
}

TEST_F(ConfigurationServiceTests, UsesDefaultsForMissingIndividualKeys)
{
    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"), kCurrentSchemaVersion}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_EQ(service.recentProjectsLimit(), kDefaultRecentProjectsLimit);
    EXPECT_EQ(service.restoreWindowGeometry(), kDefaultRestoreWindowGeometry);
    EXPECT_TRUE(service.recentProjects().empty());
    EXPECT_TRUE(service.mainWindowGeometry().isEmpty());
    EXPECT_FALSE(service.hasPendingChanges());
}

TEST_F(ConfigurationServiceTests, ReadsValidSettingsFromIniFile)
{
    const std::filesystem::path project = directory_.path() / "project.kmp";

    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"), kCurrentSchemaVersion},
                   {QStringLiteral("project/recentProjectsLimit"), 7},
                   {QStringLiteral("project/recentProjects"),
                    QStringList{toQString(project)}},
                   {QStringLiteral("ui/restoreWindowGeometry"), false},
                   {QStringLiteral("ui/mainWindowGeometry"),
                    QByteArray("geometry")}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_EQ(service.schemaVersion(), kCurrentSchemaVersion);
    EXPECT_EQ(service.recentProjectsLimit(), 7);
    EXPECT_FALSE(service.restoreWindowGeometry());
    ASSERT_EQ(service.recentProjects().size(), std::size_t{1});
    EXPECT_EQ(service.recentProjects().front().string(), project.string());
    EXPECT_EQ(service.mainWindowGeometry().toStdString(),
              std::string("geometry"));
    EXPECT_FALSE(service.hasPendingChanges());
}

TEST_F(ConfigurationServiceTests, FallsBackToDefaultsForInvalidValues)
{
    writeSettings(
        settingsPath(),
        {{QStringLiteral("meta/schemaVersion"), QStringLiteral("not-a-number")},
         {QStringLiteral("project/recentProjectsLimit"), QStringLiteral("many")},
         {QStringLiteral("project/recentProjects"), 42},
         {QStringLiteral("ui/restoreWindowGeometry"), QStringLiteral("maybe")},
         {QStringLiteral("ui/mainWindowGeometry"),
          QStringLiteral("not-bytes")}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_EQ(service.schemaVersion(), kCurrentSchemaVersion);
    EXPECT_EQ(service.recentProjectsLimit(), kDefaultRecentProjectsLimit);
    EXPECT_EQ(service.restoreWindowGeometry(), kDefaultRestoreWindowGeometry);
    EXPECT_TRUE(service.recentProjects().empty());
    EXPECT_TRUE(service.mainWindowGeometry().isEmpty());
    EXPECT_TRUE(service.hasPendingChanges());
}

TEST_F(ConfigurationServiceTests, ClampsRecentProjectsLimit)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    service.setRecentProjectsLimit(0);
    EXPECT_EQ(service.recentProjectsLimit(), kMinRecentProjectsLimit);

    service.setRecentProjectsLimit(999);
    EXPECT_EQ(service.recentProjectsLimit(), kMaxRecentProjectsLimit);

    service.setRecentProjectsLimit(7);
    EXPECT_EQ(service.recentProjectsLimit(), 7);
}

TEST_F(ConfigurationServiceTests, ClampsOutOfRangeLimitReadFromFile)
{
    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"), kCurrentSchemaVersion},
                   {QStringLiteral("project/recentProjectsLimit"), 999}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_EQ(service.recentProjectsLimit(), kMaxRecentProjectsLimit);
    EXPECT_TRUE(service.hasPendingChanges());
}

TEST_F(ConfigurationServiceTests, AppliesAndPersistsEditableSettings)
{
    const std::filesystem::path project = directory_.path() / "project.kmp";

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    ASSERT_TRUE(service.addRecentProject(project));
    ASSERT_TRUE(service.save());

    const auto applied = service.applySettings({false, 3}, true);

    ASSERT_TRUE(applied);
    EXPECT_FALSE(service.restoreWindowGeometry());
    EXPECT_EQ(service.recentProjectsLimit(), 3);
    EXPECT_TRUE(service.recentProjects().empty());
    EXPECT_FALSE(service.hasPendingChanges());

    ConfigurationService restored(settingsPath());
    ASSERT_TRUE(restored.load());

    EXPECT_FALSE(restored.restoreWindowGeometry());
    EXPECT_EQ(restored.recentProjectsLimit(), 3);
    EXPECT_TRUE(restored.recentProjects().empty());
}

TEST_F(ConfigurationServiceTests, RejectsOutOfRangeAppliedLimit)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    const auto tooSmall = service.applySettings({true, 0}, false);
    ASSERT_FALSE(tooSmall);
    EXPECT_EQ(tooSmall.error().code(),
              keymist::core::errors::ErrorCode::InvalidArgument);

    const auto tooLarge =
        service.applySettings({true, kMaxRecentProjectsLimit + 1}, false);
    ASSERT_FALSE(tooLarge);

    EXPECT_EQ(service.recentProjectsLimit(), kDefaultRecentProjectsLimit);
    EXPECT_TRUE(service.restoreWindowGeometry());
}

TEST_F(ConfigurationServiceTests, RejectsApplyWhenSettingsAreReadOnly)
{
    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"),
                    kCurrentSchemaVersion + 1}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    ASSERT_TRUE(service.isReadOnly());

    const auto applied = service.applySettings({false, 5}, false);

    ASSERT_FALSE(applied);
    EXPECT_EQ(applied.error().code(),
              keymist::core::errors::ErrorCode::FileAccessDenied);
    EXPECT_TRUE(service.restoreWindowGeometry());
    EXPECT_EQ(service.recentProjectsLimit(), kDefaultRecentProjectsLimit);
}

TEST_F(ConfigurationServiceTests, RollsBackApplyWhenSettingsCannotBeWritten)
{
    const std::filesystem::path configDirectory = directory_.path() / "config";

    ConfigurationService service(configDirectory / "keymist.ini");
    ASSERT_TRUE(service.load());
    ASSERT_TRUE(std::filesystem::is_directory(configDirectory));

    // Replace the directory with a regular file. The next save cannot create
    // the directory and must fail before touching the settings backend.
    ASSERT_TRUE(std::filesystem::remove(configDirectory));
    {
        std::ofstream blocker(configDirectory);
        ASSERT_TRUE(blocker.is_open());
        blocker << "not a directory";
    }

    const auto applied = service.applySettings({false, 4}, false);

    ASSERT_FALSE(applied);
    EXPECT_EQ(applied.error().code(),
              keymist::core::errors::ErrorCode::FileWriteFailed);
    EXPECT_TRUE(service.restoreWindowGeometry());
    EXPECT_EQ(service.recentProjectsLimit(), kDefaultRecentProjectsLimit);
}

TEST_F(ConfigurationServiceTests, RecentProjectsAreDeduplicatedAndMovedToFront)
{
    const std::filesystem::path first = directory_.path() / "first.kmp";
    const std::filesystem::path second = directory_.path() / "second.kmp";

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_TRUE(service.addRecentProject(first));
    EXPECT_TRUE(service.addRecentProject(second));
    EXPECT_TRUE(service.addRecentProject(first));

    ASSERT_EQ(service.recentProjects().size(), std::size_t{2});
    EXPECT_EQ(service.recentProjects()[0].string(), first.string());
    EXPECT_EQ(service.recentProjects()[1].string(), second.string());

    // Adding the entry that is already first is a no-op.
    EXPECT_FALSE(service.addRecentProject(first));
}

TEST_F(ConfigurationServiceTests, RecentProjectsRespectLimit)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    service.setRecentProjectsLimit(2);

    ASSERT_TRUE(service.addRecentProject(directory_.path() / "one.kmp"));
    ASSERT_TRUE(service.addRecentProject(directory_.path() / "two.kmp"));
    ASSERT_TRUE(service.addRecentProject(directory_.path() / "three.kmp"));

    ASSERT_EQ(service.recentProjects().size(), std::size_t{2});
    EXPECT_EQ(service.recentProjects()[0].filename().string(), "three.kmp");
    EXPECT_EQ(service.recentProjects()[1].filename().string(), "two.kmp");
}

TEST_F(ConfigurationServiceTests, RemovesAndClearsRecentProjects)
{
    const std::filesystem::path first = directory_.path() / "first.kmp";
    const std::filesystem::path second = directory_.path() / "second.kmp";

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    ASSERT_TRUE(service.addRecentProject(first));
    ASSERT_TRUE(service.addRecentProject(second));

    EXPECT_TRUE(service.removeRecentProject(first));
    EXPECT_FALSE(service.removeRecentProject(first));
    ASSERT_EQ(service.recentProjects().size(), std::size_t{1});
    EXPECT_EQ(service.recentProjects().front().string(), second.string());

    EXPECT_TRUE(service.clearRecentProjects());
    EXPECT_TRUE(service.recentProjects().empty());
    EXPECT_FALSE(service.clearRecentProjects());
}

TEST_F(ConfigurationServiceTests, KeepsRecentProjectsThatDoNotExist)
{
    const std::filesystem::path missing = directory_.path() / "missing.kmp";
    ASSERT_FALSE(std::filesystem::exists(missing));

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    ASSERT_TRUE(service.addRecentProject(missing));
    ASSERT_TRUE(service.save());

    ConfigurationService restored(settingsPath());
    ASSERT_TRUE(restored.load());

    ASSERT_EQ(restored.recentProjects().size(), std::size_t{1});
    EXPECT_EQ(restored.recentProjects().front().string(), missing.string());
}

TEST_F(ConfigurationServiceTests, CleansDuplicateRecentProjectsFromFile)
{
    const std::filesystem::path project = directory_.path() / "project.kmp";

    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"), kCurrentSchemaVersion},
                   {QStringLiteral("project/recentProjects"),
                    QStringList{toQString(project), toQString(project)}}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    ASSERT_EQ(service.recentProjects().size(), std::size_t{1});
    EXPECT_TRUE(service.hasPendingChanges());
}

TEST_F(ConfigurationServiceTests, IgnoresRelativeRecentProjectEntries)
{
    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"), kCurrentSchemaVersion},
                   {QStringLiteral("project/recentProjects"),
                    QStringList{QStringLiteral("relative.kmp")}}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_TRUE(service.recentProjects().empty());
    EXPECT_TRUE(service.hasPendingChanges());
}

TEST_F(ConfigurationServiceTests, TreatsNewerSchemaAsReadOnly)
{
    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"),
                    kCurrentSchemaVersion + 1},
                   {QStringLiteral("project/recentProjectsLimit"), 4}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_TRUE(service.isReadOnly());
    EXPECT_EQ(service.schemaVersion(), kCurrentSchemaVersion + 1);
    EXPECT_EQ(service.recentProjectsLimit(), 4);

    service.setRecentProjectsLimit(9);
    EXPECT_EQ(service.recentProjectsLimit(), 9);
    EXPECT_TRUE(service.save());

    ConfigurationService restored(settingsPath());
    ASSERT_TRUE(restored.load());

    EXPECT_EQ(restored.schemaVersion(), kCurrentSchemaVersion + 1);
    EXPECT_EQ(restored.recentProjectsLimit(), 4);
}

TEST_F(ConfigurationServiceTests, MigratesOlderSchemaAndPreservesSettings)
{
    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"), 0},
                   {QStringLiteral("project/recentProjectsLimit"), 4}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_FALSE(service.isReadOnly());
    EXPECT_EQ(service.schemaVersion(), kCurrentSchemaVersion);
    EXPECT_EQ(service.recentProjectsLimit(), 4);
    EXPECT_TRUE(service.hasPendingChanges());
    ASSERT_TRUE(service.save());

    ConfigurationService restored(settingsPath());
    ASSERT_TRUE(restored.load());

    EXPECT_EQ(restored.schemaVersion(), kCurrentSchemaVersion);
    EXPECT_EQ(restored.recentProjectsLimit(), 4);
}

TEST_F(ConfigurationServiceTests, PreservesUnknownSettingsKeys)
{
    writeSettings(settingsPath(),
                  {{QStringLiteral("meta/schemaVersion"), kCurrentSchemaVersion},
                   {QStringLiteral("future/unknown"),
                    QStringLiteral("keep-me")}});

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    service.setRecentProjectsLimit(6);
    ASSERT_TRUE(service.save());

    EXPECT_EQ(
        readSetting(settingsPath(), QStringLiteral("future/unknown")).toString(),
        QStringLiteral("keep-me"));
}

TEST_F(ConfigurationServiceTests, DoesNotReportPendingChangesWhenUnchanged)
{
    {
        ConfigurationService service(settingsPath());
        ASSERT_TRUE(service.load());
        ASSERT_TRUE(service.save());
    }

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    EXPECT_FALSE(service.hasPendingChanges());
    ASSERT_TRUE(service.save());
}

TEST_F(ConfigurationServiceTests, StoresOnlyApplicationSettingsKeys)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    service.setMainWindowGeometry(QByteArrayLiteral("geometry"));
    service.setRecentProjectsLimit(5);
    ASSERT_TRUE(service.addRecentProject(directory_.path() / "project.kmp"));
    ASSERT_TRUE(service.save());

    QSettings settings(toQString(settingsPath()), QSettings::IniFormat);
    const QStringList keys = settings.allKeys();

    EXPECT_TRUE(keys.contains(QStringLiteral("meta/schemaVersion")));
    EXPECT_TRUE(keys.contains(QStringLiteral("ui/mainWindowGeometry")));
    EXPECT_TRUE(keys.contains(QStringLiteral("ui/restoreWindowGeometry")));
    EXPECT_TRUE(keys.contains(QStringLiteral("project/recentProjects")));
    EXPECT_TRUE(keys.contains(QStringLiteral("project/recentProjectsLimit")));
    EXPECT_EQ(keys.size(), 5);
}

TEST_F(ConfigurationServiceTests, RejectsEmptySettingsPath)
{
    ConfigurationService service(std::filesystem::path{});

    const auto loaded = service.load();

    ASSERT_FALSE(loaded);
    EXPECT_TRUE(service.isReadOnly());
    EXPECT_FALSE(service.isLoaded());
}

TEST_F(ConfigurationServiceTests,
       ReportsFailureWhenConfigurationDirectoryCannotBeCreated)
{
    const std::filesystem::path blocker = directory_.path() / "blocker";
    {
        std::ofstream file(blocker);
        ASSERT_TRUE(file.is_open());
        file << "not a directory";
    }

    ConfigurationService service(blocker / "keymist.ini");

    const auto loaded = service.load();

    ASSERT_FALSE(loaded);
    EXPECT_TRUE(service.isReadOnly());
    EXPECT_FALSE(service.isLoaded());
}

TEST_F(ConfigurationServiceTests, LifecycleCleanupPersistsWindowGeometry)
{
    ConfigurationService service(settingsPath());
    ApplicationLifecycle lifecycle;
    Result<void> saveResult;

    ASSERT_TRUE(lifecycle.beginInitialization());
    ASSERT_TRUE(lifecycle.initialize(
        "configuration", [&service]() { return service.load(); },
        [&service, &saveResult]() { saveResult = service.save(); }));

    ASSERT_TRUE(lifecycle.initialize(
        "main window", []() { return Result<void>::success(); },
        [&service]() {
            service.setMainWindowGeometry(QByteArrayLiteral("shutdown-geometry"));
        }));

    ASSERT_TRUE(lifecycle.markReady());
    ASSERT_TRUE(lifecycle.requestShutdown());
    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_TRUE(saveResult);

    ConfigurationService restored(settingsPath());
    ASSERT_TRUE(restored.load());
    EXPECT_EQ(restored.mainWindowGeometry().toStdString(),
              std::string("shutdown-geometry"));
}

TEST(ConfigurationPathTests, UsesIniFileInConfigurationDirectory)
{
    keymist::ApplicationPaths paths;
    paths.configDirectory = std::filesystem::path("config");

    EXPECT_EQ(configurationFilePath(paths),
              std::filesystem::path("config") / "keymist.ini");
}

TEST(ConfigurationPathTests, ReturnsEmptyPathWithoutConfigurationDirectory)
{
    const keymist::ApplicationPaths paths;

    EXPECT_TRUE(configurationFilePath(paths).empty());
}

} // namespace
