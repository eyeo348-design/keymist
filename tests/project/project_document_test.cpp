#include "ProjectTestSupport.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/types/Version.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectMetadata.h"
#include "keymist/project/ProjectSettings.h"
#include "keymist/project/Track.h"

#include <gtest/gtest.h>

#include <string>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::ProjectId;
using keymist::core::types::Version;
using keymist::project::ProjectDocument;
using keymist::project::ProjectMetadata;
using keymist::project::ProjectSettings;
using keymist::project::test_support::makeClip;
using keymist::project::test_support::makeMediaId;
using keymist::project::test_support::makeMetadata;
using keymist::project::test_support::makeProject;
using keymist::project::test_support::makeProjectId;
using keymist::project::test_support::makeSettings;
using keymist::project::test_support::makeTrack;
using keymist::project::test_support::wallClock;
using keymist::project::Track;
using keymist::project::TrackType;

TEST(ProjectDocument, CreateEmptyBuildsValidDocument)
{
    const auto project = ProjectDocument::createEmpty(
        "My Project", wallClock(10), Version{0, 1, 0});
    ASSERT_TRUE(project);

    EXPECT_TRUE(project.value().isValid());
    EXPECT_TRUE(project.value().id().isValid());
    EXPECT_EQ(project.value().metadata().name(), "My Project");
    EXPECT_EQ(project.value().metadata().createdAt(), wallClock(10));
    EXPECT_TRUE(project.value().settings().isValid());
    EXPECT_TRUE(project.value().sequences().empty());
    EXPECT_TRUE(project.value().mediaLibrary().isValid());
    EXPECT_TRUE(project.value().mediaLibrary().rootBinId().isValid());
}

TEST(ProjectDocument, CreateWithExplicitIdentity)
{
    const auto id = makeProjectId();
    const auto project = ProjectDocument::create(
        id, makeMetadata("Explicit"), makeSettings());
    ASSERT_TRUE(project);
    EXPECT_EQ(project.value().id(), id);
    EXPECT_TRUE(project.value().isValid());
}

TEST(ProjectDocument, RejectsInvalidIdentityMetadataAndSettings)
{
    EXPECT_FALSE(ProjectDocument::create(ProjectId{}, makeMetadata(),
                                         makeSettings())
                     .hasValue());

    EXPECT_FALSE(
        ProjectDocument::create(makeProjectId(), ProjectMetadata{},
                                makeSettings())
            .hasValue());

    EXPECT_FALSE(
        ProjectDocument::create(makeProjectId(), makeMetadata(),
                                ProjectSettings{})
            .hasValue());
}

TEST(ProjectDocument, RejectsInvalidMetadataUpdate)
{
    auto project = makeProject();
    EXPECT_FALSE(project.setMetadata(ProjectMetadata{}).hasValue());
    EXPECT_FALSE(project.setSettings(ProjectSettings{}).hasValue());

    const auto renamed = project.metadata().withName("Renamed");
    ASSERT_TRUE(renamed);
    EXPECT_TRUE(project.setMetadata(renamed.value()));
    EXPECT_EQ(project.metadata().name(), "Renamed");
}

TEST(ProjectDocument, AddsSequencesUsingProjectDefaults)
{
    auto project = makeProject();

    const auto first = project.addSequence("Sequence 1");
    ASSERT_TRUE(first);
    EXPECT_EQ(project.sequences().size(), 1U);
    ASSERT_NE(project.findSequence(first.value()), nullptr);
    EXPECT_EQ(project.findSequence(first.value())->config(),
              project.settings().defaultSequenceConfig());

    const auto second = project.addSequence("Sequence 2");
    ASSERT_TRUE(second);
    EXPECT_NE(first.value(), second.value());
    EXPECT_EQ(project.sequences().size(), 2U);
}

TEST(ProjectDocument, RejectsInvalidSequenceCreation)
{
    auto project = makeProject();

    EXPECT_FALSE(project.addSequence("").hasValue());

    EXPECT_FALSE(project
                     .addSequence("Sequence",
                                  keymist::core::video::SequenceConfig{})
                     .hasValue());
}

TEST(ProjectDocument, RemovesEmptySequencesOnly)
{
    auto project = makeProject();

    const auto empty = project.addSequence("Empty");
    ASSERT_TRUE(empty);
    EXPECT_TRUE(project.removeSequence(empty.value()));
    EXPECT_EQ(project.findSequence(empty.value()), nullptr);
    EXPECT_FALSE(project.removeSequence(empty.value()).hasValue());

    const auto used = project.addSequence("Used");
    ASSERT_TRUE(used);
    auto track = makeTrack("Video 1", TrackType::Video, 0);
    ASSERT_TRUE(track.addClip(makeClip(makeMediaId(), 0, 0, 240000)));
    ASSERT_TRUE(project.findSequence(used.value())->addTrack(track));

    EXPECT_FALSE(project.removeSequence(used.value()).hasValue());
    ASSERT_NE(project.findSequence(used.value()), nullptr);
}

TEST(ProjectDocument, MediaLibraryIsOwnedByTheDocument)
{
    auto project = makeProject();

    const auto rootId = project.mediaLibrary().rootBinId();
    const auto folder = project.mediaLibrary().addBin("Footage", rootId);
    ASSERT_TRUE(folder);

    ASSERT_NE(project.mediaLibrary().findBin(folder.value()), nullptr);
    EXPECT_EQ(project.mediaLibrary().findBin(folder.value())->id(),
              folder.value());
}

} // namespace
