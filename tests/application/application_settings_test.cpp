#include "keymist/application/ApplicationSettings.h"
#include "keymist/application/SettingsDraft.h"

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCategory.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/errors/Result.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <utility>

namespace
{

using keymist::application::ApplicationSettingsGateway;
using keymist::application::ApplicationSettingsValues;
using keymist::application::SettingsDraft;
using keymist::application::kDefaultRecentProjectsLimit;
using keymist::application::kDefaultRestoreWindowGeometry;
using keymist::core::errors::ErrorCategory;
using keymist::core::errors::ErrorCode;
using keymist::core::errors::Result;
using keymist::core::errors::makeError;

// A standalone gateway implementation proves that the editable settings
// workflow depends only on the Qt-free application contract and does not
// require ConfigurationService, QSettings, or Qt.
class FakeSettingsGateway final : public ApplicationSettingsGateway
{
public:
    FakeSettingsGateway(ApplicationSettingsValues values,
                        std::size_t recentProjectsCount, bool readOnly)
        : values_(values), recentProjectsCount_(recentProjectsCount),
          readOnly_(readOnly)
    {
    }

    [[nodiscard]] bool restoreWindowGeometry() const noexcept override
    {
        return values_.restoreWindowGeometry;
    }

    [[nodiscard]] int recentProjectsLimit() const noexcept override
    {
        return values_.recentProjectsLimit;
    }

    [[nodiscard]] std::size_t recentProjectsCount() const noexcept override
    {
        return recentProjectsCount_;
    }

    [[nodiscard]] bool isReadOnly() const noexcept override
    {
        return readOnly_;
    }

    [[nodiscard]] Result<void>
    applySettings(const ApplicationSettingsValues &values,
                  bool clearRecentProjects) override
    {
        if (failNextApply_)
        {
            failNextApply_ = false;
            return Result<void>::failure(
                makeError(ErrorCode::FileWriteFailed,
                          ErrorCategory::Configuration,
                          "Simulated settings write failure")
                    .withModule("test"));
        }

        ++applyCount_;
        lastClearRequested_ = clearRecentProjects;
        values_ = values;

        if (clearRecentProjects)
        {
            recentProjectsCount_ = 0;
        }
        else if (recentProjectsCount_ >
                 static_cast<std::size_t>(values.recentProjectsLimit))
        {
            recentProjectsCount_ =
                static_cast<std::size_t>(values.recentProjectsLimit);
        }

        return Result<void>::success();
    }

    void failNextApply() noexcept
    {
        failNextApply_ = true;
    }

    [[nodiscard]] const ApplicationSettingsValues &storedValues() const noexcept
    {
        return values_;
    }

    [[nodiscard]] int applyCount() const noexcept
    {
        return applyCount_;
    }

    [[nodiscard]] bool lastClearRequested() const noexcept
    {
        return lastClearRequested_;
    }

private:
    ApplicationSettingsValues values_;
    std::size_t recentProjectsCount_ = 0;
    int applyCount_ = 0;
    bool readOnly_ = false;
    bool failNextApply_ = false;
    bool lastClearRequested_ = false;
};

TEST(ApplicationSettingsTest, StartsFromGatewayAndTracksDirtyAndRevert)
{
    FakeSettingsGateway gateway({false, 8}, 5, false);
    SettingsDraft draft(gateway);

    EXPECT_FALSE(draft.isDirty());
    EXPECT_FALSE(draft.restoreWindowGeometry());
    EXPECT_EQ(draft.recentProjectsLimit(), 8);
    EXPECT_EQ(draft.recentProjectsCount(), std::size_t{5});
    EXPECT_FALSE(draft.isReadOnly());
    EXPECT_TRUE(draft.isValid());

    draft.setRestoreWindowGeometry(true);
    draft.setRecentProjectsLimit(3);
    EXPECT_TRUE(draft.isDirty());
    EXPECT_TRUE(draft.values().restoreWindowGeometry);
    EXPECT_EQ(draft.values().recentProjectsLimit, 3);
    EXPECT_FALSE(gateway.storedValues().restoreWindowGeometry);
    EXPECT_EQ(gateway.storedValues().recentProjectsLimit, 8);

    draft.revert();
    EXPECT_FALSE(draft.isDirty());
    EXPECT_FALSE(draft.restoreWindowGeometry());
    EXPECT_EQ(draft.recentProjectsLimit(), 8);
    EXPECT_EQ(gateway.applyCount(), 0);
}

TEST(ApplicationSettingsTest, ResetToDefaultsMarksOnlyRealDifferences)
{
    FakeSettingsGateway modifiedGateway({false, 8}, 0, false);
    SettingsDraft modifiedDraft(modifiedGateway);

    modifiedDraft.resetToDefaults();

    EXPECT_TRUE(modifiedDraft.isDirty());
    EXPECT_TRUE(modifiedDraft.restoreWindowGeometry());
    EXPECT_EQ(modifiedDraft.recentProjectsLimit(),
              kDefaultRecentProjectsLimit);

    FakeSettingsGateway defaultGateway(
        {kDefaultRestoreWindowGeometry, kDefaultRecentProjectsLimit}, 0, false);
    SettingsDraft defaultDraft(defaultGateway);

    defaultDraft.resetToDefaults();
    EXPECT_FALSE(defaultDraft.isDirty());
    EXPECT_EQ(defaultGateway.applyCount(), 0);
}

TEST(ApplicationSettingsTest, RejectsInvalidLimitWithoutCallingGateway)
{
    FakeSettingsGateway gateway({true, kDefaultRecentProjectsLimit}, 0, false);
    SettingsDraft draft(gateway);

    draft.setRecentProjectsLimit(0);

    EXPECT_FALSE(draft.isValid());
    EXPECT_FALSE(draft.validationError().empty());

    const auto applied = draft.apply(gateway);

    ASSERT_FALSE(applied);
    EXPECT_EQ(applied.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(gateway.applyCount(), 0);
    EXPECT_EQ(gateway.storedValues().recentProjectsLimit,
              kDefaultRecentProjectsLimit);
    EXPECT_TRUE(draft.isDirty());

    draft.setRecentProjectsLimit(60);
    EXPECT_FALSE(draft.isValid());

    draft.setRecentProjectsLimit(50);
    EXPECT_TRUE(draft.isValid());
    EXPECT_TRUE(draft.validationError().empty());
}

TEST(ApplicationSettingsTest, AppliesValuesAndTruncatesLocalCount)
{
    FakeSettingsGateway gateway({true, 10}, 8, false);
    SettingsDraft draft(gateway);

    draft.setRestoreWindowGeometry(false);
    draft.setRecentProjectsLimit(6);

    const auto applied = draft.apply(gateway);

    ASSERT_TRUE(applied);
    EXPECT_EQ(gateway.applyCount(), 1);
    EXPECT_FALSE(gateway.lastClearRequested());
    EXPECT_FALSE(gateway.storedValues().restoreWindowGeometry);
    EXPECT_EQ(gateway.storedValues().recentProjectsLimit, 6);
    EXPECT_FALSE(draft.isDirty());
    EXPECT_EQ(draft.recentProjectsCount(), std::size_t{6});

    // Applying a clean draft is a no-op and does not call the gateway again.
    ASSERT_TRUE(draft.apply(gateway));
    EXPECT_EQ(gateway.applyCount(), 1);
}

TEST(ApplicationSettingsTest, ClearRecentProjectsIsAppliedOnlyOnSuccess)
{
    FakeSettingsGateway gateway({true, 10}, 3, false);
    SettingsDraft draft(gateway);

    draft.setClearRecentProjects(true);
    EXPECT_TRUE(draft.clearRecentProjects());
    EXPECT_TRUE(draft.isDirty());
    EXPECT_EQ(gateway.recentProjectsCount(), std::size_t{3});

    draft.revert();
    EXPECT_FALSE(draft.clearRecentProjects());
    EXPECT_FALSE(draft.isDirty());

    draft.setClearRecentProjects(true);
    const auto applied = draft.apply(gateway);

    ASSERT_TRUE(applied);
    EXPECT_TRUE(gateway.lastClearRequested());
    EXPECT_EQ(gateway.recentProjectsCount(), std::size_t{0});
    EXPECT_EQ(draft.recentProjectsCount(), std::size_t{0});
    EXPECT_FALSE(draft.clearRecentProjects());
    EXPECT_FALSE(draft.isDirty());
}

TEST(ApplicationSettingsTest, FailedApplyKeepsDraftDirtyAndGatewayUnchanged)
{
    FakeSettingsGateway gateway({true, 10}, 4, false);
    SettingsDraft draft(gateway);

    draft.setRestoreWindowGeometry(false);
    draft.setRecentProjectsLimit(2);
    gateway.failNextApply();

    const auto failed = draft.apply(gateway);

    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error().code(), ErrorCode::FileWriteFailed);
    EXPECT_EQ(gateway.applyCount(), 0);
    EXPECT_TRUE(gateway.storedValues().restoreWindowGeometry);
    EXPECT_EQ(gateway.storedValues().recentProjectsLimit, 10);
    EXPECT_EQ(draft.recentProjectsCount(), std::size_t{4});
    EXPECT_TRUE(draft.isDirty());

    const auto retried = draft.apply(gateway);

    ASSERT_TRUE(retried);
    EXPECT_EQ(gateway.applyCount(), 1);
    EXPECT_FALSE(gateway.storedValues().restoreWindowGeometry);
    EXPECT_EQ(gateway.storedValues().recentProjectsLimit, 2);
    EXPECT_EQ(draft.recentProjectsCount(), std::size_t{2});
    EXPECT_FALSE(draft.isDirty());
}

TEST(ApplicationSettingsTest, ReadOnlyGatewayRejectsApply)
{
    FakeSettingsGateway gateway({true, 10}, 2, true);
    SettingsDraft draft(gateway);

    EXPECT_TRUE(draft.isReadOnly());

    draft.setRecentProjectsLimit(4);

    const auto applied = draft.apply(gateway);

    ASSERT_FALSE(applied);
    EXPECT_EQ(applied.error().code(), ErrorCode::FileAccessDenied);
    EXPECT_EQ(gateway.applyCount(), 0);
    EXPECT_EQ(gateway.storedValues().recentProjectsLimit, 10);
    EXPECT_TRUE(draft.isDirty());
}

} // namespace
