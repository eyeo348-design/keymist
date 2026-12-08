#include "ProjectTestSupport.h"

#include "keymist/core/types/TimeValue.h"
#include "keymist/project/ProjectValidation.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

namespace
{

using keymist::core::types::TimeValue;
using keymist::media::MediaAvailability;
using keymist::media::MediaCategory;
using keymist::media::MetadataStatus;
using keymist::project::test_support::addSource;
using keymist::project::test_support::makeAsset;
using keymist::project::test_support::makeClip;
using keymist::project::test_support::makeMediaId;
using keymist::project::test_support::makeMediaSource;
using keymist::project::test_support::makeMediaSourceId;
using keymist::project::test_support::makeProject;
using keymist::project::test_support::makeTrack;
using keymist::project::TrackType;
using keymist::project::validateProject;
using keymist::project::ValidationCode;
using keymist::project::ValidationReport;
using keymist::project::ValidationSeverity;

struct Fixture
{
    keymist::project::ProjectDocument project;
    keymist::core::types::MediaId mediaId;
    keymist::core::types::MediaSourceId sourceId;
    keymist::core::types::SequenceId sequenceId;
};

Fixture makePopulatedProject(std::int64_t sourceDurationTicks = 2400000)
{
    Fixture fixture;
    fixture.project = makeProject();
    fixture.mediaId = makeMediaId();
    fixture.sourceId = makeMediaSourceId();

    addSource(fixture.project,
              makeMediaSource(fixture.sourceId, MediaAvailability::Available,
                              MediaCategory::Video,
                              TimeValue::fromTicks(sourceDurationTicks),
                              MetadataStatus::Detected));

    const auto rootId = fixture.project.mediaLibrary().rootBinId();
    EXPECT_TRUE(fixture.project.mediaLibrary().addAsset(
        makeAsset(fixture.mediaId, rootId, fixture.sourceId)));

    const auto sequence = fixture.project.addSequence("Sequence 1");
    EXPECT_TRUE(sequence);
    fixture.sequenceId = sequence.valueOr(keymist::core::types::SequenceId{});

    auto track = makeTrack("Video 1", TrackType::Video, 0);
    EXPECT_TRUE(track.addClip(
        makeClip(fixture.mediaId, 0, 0, 240000)));
    EXPECT_TRUE(
        fixture.project.findSequence(fixture.sequenceId)->addTrack(track));

    return fixture;
}

TEST(ProjectValidation, ValidProjectHasNoIssues)
{
    auto fixture = makePopulatedProject();
    const auto report = validateProject(fixture.project);

    EXPECT_TRUE(report.empty());
    EXPECT_TRUE(report.isValid());
    EXPECT_FALSE(report.hasFatalErrors());
    EXPECT_FALSE(report.hasWarnings());
}

TEST(ProjectValidation, MissingMediaIsAWarningNotAnError)
{
    auto project = makeProject();
    const auto rootId = project.mediaLibrary().rootBinId();
    const auto mediaId = makeMediaId();
    const auto sourceId = makeMediaSourceId();

    addSource(project,
              makeMediaSource(sourceId, MediaAvailability::Missing,
                              MediaCategory::Video,
                              TimeValue::fromTicks(2400000),
                              MetadataStatus::Detected));

    ASSERT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, sourceId)));

    const auto report = validateProject(project);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.hasWarnings());
    EXPECT_TRUE(report.contains(ValidationCode::MediaFileMissing));
    EXPECT_FALSE(report.contains(ValidationCode::UnknownMediaReference));
    EXPECT_FALSE(report.contains(ValidationCode::UnknownMediaSourceReference));
}

TEST(ProjectValidation, UnknownMetadataIsAWarning)
{
    auto project = makeProject();
    const auto rootId = project.mediaLibrary().rootBinId();
    const auto mediaId = makeMediaId();
    const auto sourceId = makeMediaSourceId();

    addSource(project,
              makeMediaSource(sourceId, MediaAvailability::Available,
                              MediaCategory::Video, std::nullopt,
                              MetadataStatus::NotAnalyzed));

    ASSERT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(mediaId, rootId, sourceId)));

    const auto report = validateProject(project);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::UnknownMediaMetadata));
    EXPECT_FALSE(report.contains(ValidationCode::InvalidMediaAsset));
}

TEST(ProjectValidation, DanglingMediaReferenceIsFatal)
{
    auto project = makeProject();
    const auto sequence = project.addSequence("Sequence 1");
    ASSERT_TRUE(sequence);

    auto track = makeTrack("Video 1", TrackType::Video, 0);
    ASSERT_TRUE(track.addClip(
        makeClip(makeMediaId(), 0, 0, 240000)));
    ASSERT_TRUE(project.findSequence(sequence.value())->addTrack(track));

    const auto report = validateProject(project);
    EXPECT_FALSE(report.isValid());
    EXPECT_TRUE(report.hasFatalErrors());
    EXPECT_TRUE(report.contains(ValidationCode::UnknownMediaReference));
}

TEST(ProjectValidation, AssetWithoutMediaSourceIsFatal)
{
    auto project = makeProject();
    const auto rootId = project.mediaLibrary().rootBinId();

    ASSERT_TRUE(project.mediaLibrary().addAsset(
        makeAsset(makeMediaId(), rootId, makeMediaSourceId())));

    const auto report = validateProject(project);
    EXPECT_FALSE(report.isValid());
    EXPECT_TRUE(report.hasFatalErrors());
    EXPECT_TRUE(report.contains(ValidationCode::UnknownMediaSourceReference));
}

TEST(ProjectValidation, SourceRangeBeyondKnownDurationIsAnError)
{
    auto fixture = makePopulatedProject(240000);
    auto *sequence = fixture.project.findSequence(fixture.sequenceId);
    ASSERT_NE(sequence, nullptr);
    ASSERT_EQ(sequence->tracks().size(), 1U);

    auto *track = sequence->findTrack(sequence->tracks().front().id());
    ASSERT_NE(track, nullptr);
    const auto clipId = track->clips().front().id();
    ASSERT_TRUE(track->removeClip(clipId));
    ASSERT_TRUE(track->addClip(
        makeClip(fixture.mediaId, 0, 0, 480000)));

    const auto report = validateProject(fixture.project);
    EXPECT_FALSE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::SourceRangeExceedsDuration));
}

TEST(ProjectValidation, OverlappingClipsAreWarnings)
{
    auto fixture = makePopulatedProject();
    auto *sequence = fixture.project.findSequence(fixture.sequenceId);
    ASSERT_NE(sequence, nullptr);
    auto *track = sequence->findTrack(sequence->tracks().front().id());
    ASSERT_NE(track, nullptr);
    ASSERT_TRUE(track->addClip(makeClip(fixture.mediaId, 1000, 0, 240000)));

    const auto report = validateProject(fixture.project);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::OverlappingClips));
    EXPECT_EQ(report.count(ValidationSeverity::Warning), 1U);
}

TEST(ProjectValidation, ValidationDoesNotMutateTheProject)
{
    auto fixture = makePopulatedProject();
    const auto before = fixture.project;

    const auto report = validateProject(fixture.project);
    EXPECT_TRUE(report.empty());
    EXPECT_EQ(fixture.project, before);
}

TEST(ProjectValidation, RemovingMediaLeavesAClipDangling)
{
    auto fixture = makePopulatedProject();
    ASSERT_TRUE(fixture.project.mediaLibrary().removeAsset(fixture.mediaId));

    const auto report = validateProject(fixture.project);
    EXPECT_FALSE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::UnknownMediaReference));
}

TEST(ProjectValidation, MissingMediaDoesNotInvalidateUnrelatedObjects)
{
    auto fixture = makePopulatedProject();
    const auto rootId = fixture.project.mediaLibrary().rootBinId();
    const auto extraSourceId = makeMediaSourceId();

    addSource(fixture.project,
              makeMediaSource(extraSourceId, MediaAvailability::Missing,
                              MediaCategory::Audio, std::nullopt,
                              MetadataStatus::Detected, false));

    ASSERT_TRUE(fixture.project.mediaLibrary().addAsset(
        makeAsset(makeMediaId(), rootId, extraSourceId)));

    const auto report = validateProject(fixture.project);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.contains(ValidationCode::MediaFileMissing));
    EXPECT_EQ(report.count(ValidationSeverity::Fatal), 0U);
    EXPECT_EQ(report.count(ValidationSeverity::Error), 0U);
}

} // namespace
