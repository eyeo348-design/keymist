#include "MediaTestSupport.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/media/MediaCatalog.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <utility>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::media::MediaAvailability;
using keymist::media::MediaCatalog;
using keymist::media::MediaCategory;
using keymist::media::MediaSourceUpdate;
using keymist::media::MetadataStatus;
using keymist::media::test_support::makeInfo;
using keymist::media::test_support::makeSource;
using keymist::media::test_support::makeSourceId;

TEST(MediaCatalog, AddsFindsAndRemovesSources)
{
    MediaCatalog catalog;
    EXPECT_TRUE(catalog.isValid());
    EXPECT_TRUE(catalog.sources().empty());

    const auto id = makeSourceId();
    const auto source = makeSource(id, makeInfo());
    ASSERT_TRUE(catalog.addSource(source));

    EXPECT_EQ(catalog.sources().size(), 1U);
    EXPECT_TRUE(catalog.contains(id));
    ASSERT_NE(catalog.findSource(id), nullptr);
    EXPECT_EQ(catalog.findSource(id)->id(), id);

    ASSERT_TRUE(catalog.removeSource(id));
    EXPECT_FALSE(catalog.contains(id));
    EXPECT_TRUE(catalog.sources().empty());
}

TEST(MediaCatalog, RejectsDuplicateAndUnknownSources)
{
    MediaCatalog catalog;
    const auto id = makeSourceId();

    ASSERT_TRUE(catalog.addSource(makeSource(id, makeInfo())));
    EXPECT_FALSE(catalog.addSource(makeSource(id, makeInfo())).hasValue());

    const auto missing = makeSourceId();
    const auto remove = catalog.removeSource(missing);
    ASSERT_TRUE(remove.hasError());
    EXPECT_EQ(remove.error().code(), ErrorCode::UnknownMediaSource);

    const auto relink =
        catalog.relinkSource(missing, std::filesystem::path("D:/b.mp4"));
    ASSERT_TRUE(relink.hasError());
    EXPECT_EQ(relink.error().code(), ErrorCode::UnknownMediaSource);

    MediaSourceUpdate update;
    update.status = MetadataStatus::Detected;
    const auto updated = catalog.updateSource(missing, update);
    ASSERT_TRUE(updated.hasError());
    EXPECT_EQ(updated.error().code(), ErrorCode::UnknownMediaSource);
}

TEST(MediaCatalog, RelinkPreservesIdentityAndMetadata)
{
    MediaCatalog catalog;
    const auto id = makeSourceId();
    ASSERT_TRUE(catalog.addSource(makeSource(
        id, makeInfo(MediaCategory::Video, MediaAvailability::Missing))));

    ASSERT_TRUE(catalog.relinkSource(
        id, std::filesystem::path("D:/media/relinked.mp4")));

    const auto *source = catalog.findSource(id);
    ASSERT_NE(source, nullptr);
    EXPECT_EQ(source->id(), id);
    EXPECT_EQ(source->location().originalPath(),
              std::filesystem::path("C:/media/sample.mp4"));
    EXPECT_EQ(source->location().currentPath(),
              std::filesystem::path("D:/media/relinked.mp4"));
    EXPECT_EQ(source->location().availability(),
              MediaAvailability::Unverified);
    EXPECT_EQ(source->category(), MediaCategory::Video);
}

TEST(MediaCatalog, UpdatesAvailabilityWithoutTouchingIdentity)
{
    MediaCatalog catalog;
    const auto id = makeSourceId();
    ASSERT_TRUE(catalog.addSource(makeSource(id, makeInfo())));

    ASSERT_TRUE(catalog.setSourceAvailability(id, MediaAvailability::Missing));

    const auto *source = catalog.findSource(id);
    ASSERT_NE(source, nullptr);
    EXPECT_EQ(source->id(), id);
    EXPECT_EQ(source->location().availability(), MediaAvailability::Missing);
    EXPECT_TRUE(source->location().requiresAttention());
}

TEST(MediaCatalog, AppliesPartialMetadataUpdates)
{
    MediaCatalog catalog;
    const auto id = makeSourceId();
    ASSERT_TRUE(catalog.addSource(makeSource(
        id, makeInfo(MediaCategory::Video, MediaAvailability::Available,
                     std::nullopt, MetadataStatus::NotAnalyzed))));

    MediaSourceUpdate update;
    update.status = MetadataStatus::Detected;
    update.category = MediaCategory::Audio;

    ASSERT_TRUE(catalog.updateSource(id, update));

    const auto *source = catalog.findSource(id);
    ASSERT_NE(source, nullptr);
    EXPECT_EQ(source->status(), MetadataStatus::Detected);
    EXPECT_EQ(source->category(), MediaCategory::Audio);
}

TEST(MediaCatalog, EqualityIncludesSourceContents)
{
    const auto id = makeSourceId();

    MediaCatalog first;
    ASSERT_TRUE(first.addSource(makeSource(id, makeInfo())));

    MediaCatalog second;
    ASSERT_TRUE(second.addSource(makeSource(id, makeInfo())));

    EXPECT_EQ(first, second);

    ASSERT_TRUE(second.setSourceAvailability(id, MediaAvailability::Offline));
    EXPECT_NE(first, second);
}

} // namespace
