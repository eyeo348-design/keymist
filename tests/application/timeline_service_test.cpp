#include "ApplicationTestSupport.h"

#include "TemporaryDirectory.h"

#include "keymist/application/ProjectSession.h"
#include "keymist/application/TimelineService.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/video/SequenceConfig.h"
#include "keymist/project/Marker.h"
#include "keymist/project/Sequence.h"
#include "keymist/project_io/ProjectFile.h"

#include <gtest/gtest.h>

#include <memory>
#include <utility>

namespace keymist::application
{
namespace
{

using core::errors::ErrorCode;
using core::types::MarkerId;
using core::types::SequenceId;
using core::types::TimeValue;
using core::types::Version;
using core::video::SequenceConfig;
using keymist::test::TemporaryDirectory;
using test_support::wallClock;

class TimelineServiceTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        now_ = wallClock(1700000000);
        session_ = std::make_unique<ProjectSession>(
            Version{0, 1, 0}, [this]() { return now_; });
        ASSERT_TRUE(session_->createNew("Timeline Project"));
        ASSERT_TRUE(session_->saveAs(directory_.path() / "timeline.keymist"));
        ASSERT_FALSE(session_->isModified());
    }

    TemporaryDirectory directory_{"keymist-application-timeline"};
    project::WallClockTime now_;
    std::unique_ptr<ProjectSession> session_;
};

TEST(TimelineServiceStandaloneTest, RejectsTimelineOperationsWithoutActiveProject)
{
    ProjectSession session(Version{0, 1, 0}, []() { return wallClock(1); });
    TimelineService service(session);

    const auto added = service.addSequence({"Sequence 1", std::nullopt});
    ASSERT_FALSE(added);
    EXPECT_EQ(added.error().code(), ErrorCode::ResourceUnavailable);

    const auto removed = service.removeSequence(SequenceId{});
    ASSERT_FALSE(removed);
    EXPECT_EQ(removed.error().code(), ErrorCode::ResourceUnavailable);
}

TEST_F(TimelineServiceTest, AddsSequenceWithDefaultAndExplicitConfigurations)
{
    TimelineService service(*session_);
    const project::ProjectDocument before = *session_->project();

    const auto withDefault = service.addSequence({"Sequence 1", std::nullopt});
    ASSERT_TRUE(withDefault) << withDefault.error().format();
    EXPECT_TRUE(session_->isModified());
    ASSERT_NE(session_->project(), nullptr);
    const project::ProjectDocument *project = session_->project();
    ASSERT_EQ(project->sequences().size(), 1u);
    const project::Sequence *defaultSequence =
        project->findSequence(withDefault.value());
    ASSERT_NE(defaultSequence, nullptr);
    EXPECT_EQ(defaultSequence->name(), "Sequence 1");
    EXPECT_EQ(defaultSequence->config(),
              project->settings().defaultSequenceConfig());
    EXPECT_FALSE(session_->validationReport()->hasErrors());
    EXPECT_FALSE(session_->validate().hasErrors());

    const auto customConfig = SequenceConfig::fromProfile("hd_720p_60_bt709");
    ASSERT_TRUE(customConfig);
    EXPECT_NE(customConfig.value(),
              project->settings().defaultSequenceConfig());

    const auto withExplicit =
        service.addSequence({"Sequence 2", customConfig.value()});
    ASSERT_TRUE(withExplicit) << withExplicit.error().format();
    EXPECT_NE(withExplicit.value(), withDefault.value());
    EXPECT_EQ(session_->project()->sequences().size(), 2u);
    const project::Sequence *customSequence =
        session_->project()->findSequence(withExplicit.value());
    ASSERT_NE(customSequence, nullptr);
    EXPECT_EQ(customSequence->name(), "Sequence 2");
    EXPECT_EQ(customSequence->config(), customConfig.value());
    EXPECT_FALSE(session_->validationReport()->hasErrors());

    // The new timeline can be persisted through the project I/O path.
    const std::filesystem::path savedPath =
        directory_.path() / "with-sequences.keymist";
    ASSERT_TRUE(session_->saveAs(savedPath));
    const auto loaded = project_io::loadProject(savedPath);
    ASSERT_TRUE(loaded) << loaded.error().format();
    EXPECT_EQ(loaded.value().document, *session_->project());
    EXPECT_FALSE(loaded.value().validation.hasErrors());
    (void)before;
}

TEST_F(TimelineServiceTest, RejectsInvalidSequenceRequestsWithoutMutation)
{
    TimelineService service(*session_);
    const project::ProjectDocument before = *session_->project();

    const auto invalidName = service.addSequence({"", std::nullopt});
    ASSERT_FALSE(invalidName);
    EXPECT_EQ(invalidName.error().code(), ErrorCode::InvalidArgument);
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(*session_->project(), before);

    const auto invalidConfig =
        service.addSequence({"Invalid Config", SequenceConfig{}});
    ASSERT_FALSE(invalidConfig);
    EXPECT_EQ(invalidConfig.error().code(), ErrorCode::InvalidArgument);
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(*session_->project(), before);

    const auto unknownId = SequenceId::generate();
    ASSERT_TRUE(unknownId);
    const auto removeUnknown = service.removeSequence(unknownId.value());
    ASSERT_FALSE(removeUnknown);
    EXPECT_EQ(removeUnknown.error().code(), ErrorCode::InvalidArgument);
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(*session_->project(), before);
}

TEST_F(TimelineServiceTest, RemovesEmptySequenceAndMarksSessionModified)
{
    TimelineService service(*session_);

    const auto added = service.addSequence({"Removable", std::nullopt});
    ASSERT_TRUE(added);
    ASSERT_TRUE(session_->save());
    ASSERT_FALSE(session_->isModified());

    const auto removed = service.removeSequence(added.value());
    ASSERT_TRUE(removed) << removed.error().format();
    EXPECT_TRUE(session_->isModified());
    EXPECT_TRUE(session_->project()->sequences().empty());
    EXPECT_EQ(session_->project()->findSequence(added.value()), nullptr);

    const project::ProjectDocument afterRemove = *session_->project();
    const auto removedAgain = service.removeSequence(added.value());
    ASSERT_FALSE(removedAgain);
    EXPECT_EQ(removedAgain.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session_->project(), afterRemove);
    EXPECT_TRUE(session_->isModified());
}

TEST_F(TimelineServiceTest, RefusesToRemoveNonEmptySequence)
{
    TimelineService service(*session_);

    const auto added = service.addSequence({"Marked", std::nullopt});
    ASSERT_TRUE(added);

    project::ProjectDocument candidate = *session_->project();
    const auto marker = project::Marker::create("Start", TimeValue::fromTicks(10));
    ASSERT_TRUE(marker);
    ASSERT_TRUE(candidate.findSequence(added.value())->addMarker(marker.value()));
    ASSERT_TRUE(session_->replaceProject(std::move(candidate)));
    ASSERT_TRUE(session_->save());
    ASSERT_FALSE(session_->isModified());

    const project::ProjectDocument before = *session_->project();
    const auto rejected = service.removeSequence(added.value());
    ASSERT_FALSE(rejected);
    EXPECT_EQ(rejected.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_FALSE(session_->isModified());
    ASSERT_NE(session_->project()->findSequence(added.value()), nullptr);
}

} // namespace
} // namespace keymist::application
