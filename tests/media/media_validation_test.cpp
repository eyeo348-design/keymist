#include "MediaTestSupport.h"

#include "keymist/media/MediaCatalog.h"
#include "keymist/media/MediaValidation.h"

#include <gtest/gtest.h>

#include <string>
#include <utility>

namespace
{

using keymist::media::MediaAvailability;
using keymist::media::MediaCatalog;
using keymist::media::MediaCategory;
using keymist::media::MediaSource;
using keymist::media::MediaValidationCode;
using keymist::media::MediaValidationSeverity;
using keymist::media::MetadataStatus;
using keymist::media::test_support::makeInfo;
using keymist::media::test_support::makeSource;
using keymist::media::test_support::makeSourceId;
using keymist::media::validateMediaCatalog;
using keymist::media::validateMediaSource;

TEST(MediaValidation, ValidDetectedSourceHasNoIssues)
{
    const auto source = makeSource(makeSourceId(), makeInfo());

    const auto report = validateMediaSource(source);
    EXPECT_TRUE(report.empty());
    EXPECT_TRUE(report.isValid());
    EXPECT_FALSE(report.hasWarnings());
}

TEST(MediaValidation, MissingMediaIsAWarning)
{
    const auto source = makeSource(
        makeSourceId(),
        makeInfo(MediaCategory::Video, MediaAvailability::Missing));

    const auto report = validateMediaSource(source);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.contains(MediaValidationCode::MediaMissing));
    EXPECT_EQ(report.count(MediaValidationSeverity::Warning), 1U);
}

TEST(MediaValidation, UnverifiedAvailabilityIsNotAnIssue)
{
    const auto source = makeSource(
        makeSourceId(),
        makeInfo(MediaCategory::Video, MediaAvailability::Unverified));

    const auto report = validateMediaSource(source);
    EXPECT_TRUE(report.empty());
}

TEST(MediaValidation, EveryIncompleteMetadataStateIsReported)
{
    const auto check = [](MetadataStatus status, MediaValidationCode code)
    {
        const auto source =
            makeSource(makeSourceId(),
                       makeInfo(MediaCategory::Video,
                                MediaAvailability::Available, std::nullopt,
                                status));
        const auto report = validateMediaSource(source);
        EXPECT_TRUE(report.isValid()) << static_cast<int>(status);
        EXPECT_TRUE(report.contains(code)) << static_cast<int>(status);
    };

    check(MetadataStatus::Unknown, MediaValidationCode::MetadataUnknown);
    check(MetadataStatus::NotAnalyzed,
          MediaValidationCode::MetadataNotAnalyzed);
    check(MetadataStatus::Partial, MediaValidationCode::MetadataPartial);
    check(MetadataStatus::Failed,
          MediaValidationCode::MetadataDetectionFailed);
    check(MetadataStatus::Unavailable,
          MediaValidationCode::MetadataUnavailable);
}

TEST(MediaValidation, UnknownCategoryIsAWarning)
{
    const auto source = makeSource(
        makeSourceId(),
        makeInfo(MediaCategory::Unknown, MediaAvailability::Available,
                 std::nullopt, MetadataStatus::Detected));

    const auto report = validateMediaSource(source);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.contains(MediaValidationCode::UnknownMediaCategory));
}

TEST(MediaValidation, DefaultSourceIsStructurallyBroken)
{
    const MediaSource source;

    const auto report = validateMediaSource(source);
    EXPECT_FALSE(report.isValid());
    EXPECT_TRUE(report.hasFatalErrors());
    EXPECT_TRUE(report.contains(MediaValidationCode::InvalidSourceIdentity));
    EXPECT_TRUE(report.contains(MediaValidationCode::InvalidLocation));
}

TEST(MediaValidation, CatalogReportAggregatesSources)
{
    MediaCatalog catalog;
    const auto valid = makeSource(makeSourceId(), makeInfo());
    const auto missing = makeSource(
        makeSourceId(),
        makeInfo(MediaCategory::Video, MediaAvailability::Missing));

    ASSERT_TRUE(catalog.addSource(valid));
    ASSERT_TRUE(catalog.addSource(missing));

    const auto report = validateMediaCatalog(catalog);
    EXPECT_TRUE(report.isValid());
    EXPECT_TRUE(report.contains(MediaValidationCode::MediaMissing));
}

TEST(MediaValidation, ValidationDoesNotMutateTheSource)
{
    const auto source = makeSource(makeSourceId(), makeInfo());

    const auto report = validateMediaSource(source);
    EXPECT_TRUE(report.empty());
    EXPECT_EQ(source, makeSource(source.id(), makeInfo()));
}

} // namespace
