#include "configuration/ConfigurationService.h"
#include "keymist/application/SettingsDraft.h"

#include "TemporaryDirectory.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/logging/LogConfig.h"
#include "keymist/core/logging/Logger.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

namespace
{

using keymist::application::SettingsDraft;
using keymist::application::kDefaultRecentProjectsLimit;
using keymist::application::kDefaultRestoreWindowGeometry;
using keymist::application::kMaxRecentProjectsLimit;
using keymist::application::kMinRecentProjectsLimit;
using keymist::configuration::ConfigurationService;
using keymist::core::errors::ErrorCode;
using keymist::core::logging::LogConfig;
using keymist::core::logging::Logger;
using keymist::test::TemporaryDirectory;

class SettingsDraftTests : public ::testing::Test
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

TEST_F(SettingsDraftTests, StartsCleanWithServiceValues)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    SettingsDraft draft(service);

    EXPECT_EQ(draft.restoreWindowGeometry(), kDefaultRestoreWindowGeometry);
    EXPECT_EQ(draft.recentProjectsLimit(), kDefaultRecentProjectsLimit);
    EXPECT_FALSE(draft.clearRecentProjects());
    EXPECT_FALSE(draft.isDirty());
    EXPECT_TRUE(draft.isValid());
    EXPECT_TRUE(draft.validationError().empty());
    EXPECT_FALSE(draft.isReadOnly());
}

TEST_F(SettingsDraftTests, TracksChangesAndRevertsThem)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    SettingsDraft draft(service);

    draft.setRestoreWindowGeometry(false);
    EXPECT_TRUE(draft.isDirty());

    draft.setRecentProjectsLimit(4);
    EXPECT_TRUE(draft.isDirty());

    draft.revert();

    EXPECT_FALSE(draft.isDirty());
    EXPECT_TRUE(draft.restoreWindowGeometry());
    EXPECT_EQ(draft.recentProjectsLimit(), kDefaultRecentProjectsLimit);
}

TEST_F(SettingsDraftTests, ResetToDefaultsMarksOnlyRealChanges)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    ASSERT_TRUE(service.applySettings({false, 3}, false));

    SettingsDraft draft(service);
    ASSERT_FALSE(draft.isDirty());

    draft.resetToDefaults();

    EXPECT_TRUE(draft.isDirty());
    EXPECT_TRUE(draft.restoreWindowGeometry());
    EXPECT_EQ(draft.recentProjectsLimit(), kDefaultRecentProjectsLimit);

    draft.revert();
    EXPECT_FALSE(draft.isDirty());
}

TEST_F(SettingsDraftTests, ValidatesTheRecentProjectsLimit)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    SettingsDraft draft(service);

    draft.setRecentProjectsLimit(kMinRecentProjectsLimit - 1);
    EXPECT_FALSE(draft.isValid());
    EXPECT_FALSE(draft.validationError().empty());

    draft.setRecentProjectsLimit(kMaxRecentProjectsLimit + 1);
    EXPECT_FALSE(draft.isValid());

    draft.setRecentProjectsLimit(kMaxRecentProjectsLimit);
    EXPECT_TRUE(draft.isValid());
    EXPECT_TRUE(draft.validationError().empty());
}

TEST_F(SettingsDraftTests, InvalidDraftCannotBeApplied)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    SettingsDraft draft(service);
    draft.setRecentProjectsLimit(0);

    const auto applied = draft.apply(service);

    ASSERT_FALSE(applied);
    EXPECT_EQ(applied.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(service.recentProjectsLimit(), kDefaultRecentProjectsLimit);
    EXPECT_TRUE(draft.isDirty());
}

TEST_F(SettingsDraftTests, ApplyPersistsValuesAndBecomesClean)
{
    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());

    SettingsDraft draft(service);
    draft.setRestoreWindowGeometry(false);
    draft.setRecentProjectsLimit(6);

    ASSERT_TRUE(draft.apply(service));

    EXPECT_FALSE(draft.isDirty());
    EXPECT_FALSE(service.restoreWindowGeometry());
    EXPECT_EQ(service.recentProjectsLimit(), 6);

    ConfigurationService restored(settingsPath());
    ASSERT_TRUE(restored.load());
    EXPECT_FALSE(restored.restoreWindowGeometry());
    EXPECT_EQ(restored.recentProjectsLimit(), 6);
}

TEST_F(SettingsDraftTests, ClearRecentProjectsHappensOnlyOnApply)
{
    const std::filesystem::path project = directory_.path() / "project.kmp";

    ConfigurationService service(settingsPath());
    ASSERT_TRUE(service.load());
    ASSERT_TRUE(service.addRecentProject(project));
    ASSERT_TRUE(service.save());

    SettingsDraft draft(service);
    ASSERT_EQ(draft.recentProjectsCount(), std::size_t{1});

    draft.setClearRecentProjects(true);

    EXPECT_TRUE(draft.clearRecentProjects());
    EXPECT_TRUE(draft.isDirty());
    EXPECT_EQ(service.recentProjects().size(), std::size_t{1});

    draft.revert();
    EXPECT_FALSE(draft.clearRecentProjects());
    EXPECT_FALSE(draft.isDirty());

    draft.setClearRecentProjects(true);
    ASSERT_TRUE(draft.apply(service));

    EXPECT_FALSE(draft.clearRecentProjects());
    EXPECT_EQ(draft.recentProjectsCount(), std::size_t{0});
    EXPECT_TRUE(service.recentProjects().empty());
}

TEST_F(SettingsDraftTests, ApplyFailsWhenServiceIsReadOnly)
{
    // A newer schema makes the service read-only, matching a file written by a
    // future Keymist version.
    {
        std::ofstream file(settingsPath());
        ASSERT_TRUE(file.is_open());
        file << "[meta]\nschemaVersion=99\n"
             << "[project]\nrecentProjectsLimit=5\n";
    }

    ConfigurationService newerService(settingsPath());
    ASSERT_TRUE(newerService.load());
    ASSERT_TRUE(newerService.isReadOnly());

    SettingsDraft draft(newerService);
    EXPECT_TRUE(draft.isReadOnly());

    draft.setRecentProjectsLimit(2);
    const auto applied = draft.apply(newerService);

    ASSERT_FALSE(applied);
    EXPECT_EQ(applied.error().code(), ErrorCode::FileAccessDenied);
    EXPECT_EQ(newerService.recentProjectsLimit(), 5);
}

TEST_F(SettingsDraftTests, ApplyFailureLeavesServiceValuesUnchanged)
{
    const std::filesystem::path configDirectory = directory_.path() / "config";

    ConfigurationService service(configDirectory / "keymist.ini");
    ASSERT_TRUE(service.load());

    SettingsDraft draft(service);
    draft.setRestoreWindowGeometry(false);
    draft.setRecentProjectsLimit(2);

    ASSERT_TRUE(std::filesystem::remove(configDirectory));
    {
        std::ofstream blocker(configDirectory);
        ASSERT_TRUE(blocker.is_open());
        blocker << "not a directory";
    }

    const auto applied = draft.apply(service);

    ASSERT_FALSE(applied);
    EXPECT_EQ(applied.error().code(), ErrorCode::FileWriteFailed);
    EXPECT_TRUE(service.restoreWindowGeometry());
    EXPECT_EQ(service.recentProjectsLimit(), kDefaultRecentProjectsLimit);
    EXPECT_TRUE(draft.isDirty());
}

} // namespace
