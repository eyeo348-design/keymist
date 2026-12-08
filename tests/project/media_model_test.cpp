#include "ProjectTestSupport.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/project/MediaAsset.h"
#include "keymist/project/MediaBin.h"
#include "keymist/project/MediaLibrary.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::MediaId;
using keymist::project::MediaAsset;
using keymist::project::MediaAssetInfo;
using keymist::project::MediaAvailability;
using keymist::project::MediaBin;
using keymist::project::MediaLibrary;
using keymist::project::MediaType;
using keymist::project::test_support::makeAsset;
using keymist::project::test_support::makeBinId;
using keymist::project::test_support::makeMediaId;
using keymist::project::test_support::makeReference;

TEST(MediaReference, RelinkUpdatesCurrentPathAndKeepsOriginal)
{
    const auto reference = keymist::project::MediaReference::create(
        std::filesystem::path("C:/media/a.mp4"),
        std::filesystem::path("C:/media/a.mp4"),
        MediaAvailability::Available);
    ASSERT_TRUE(reference);
    EXPECT_TRUE(reference.value().isAvailable());

    const auto relinked =
        reference.value().relinked(std::filesystem::path("D:/media/b.mp4"));
    ASSERT_TRUE(relinked);
    EXPECT_EQ(relinked.value().originalPath(),
              std::filesystem::path("C:/media/a.mp4"));
    EXPECT_EQ(relinked.value().currentPath(),
              std::filesystem::path("D:/media/b.mp4"));
    EXPECT_TRUE(relinked.value().isAvailable());
}

TEST(MediaReference, RejectsEmptyPathsAndUnknownAvailability)
{
    EXPECT_FALSE(keymist::project::MediaReference::create(
                     {}, std::filesystem::path("b.mp4"),
                     MediaAvailability::Available)
                     .hasValue());
    EXPECT_FALSE(keymist::project::MediaReference::create(
                     std::filesystem::path("a.mp4"), {},
                     MediaAvailability::Available)
                     .hasValue());
    EXPECT_FALSE(keymist::project::MediaReference::create(
                     std::filesystem::path("a.mp4"),
                     std::filesystem::path("a.mp4"),
                     static_cast<MediaAvailability>(99))
                     .hasValue());
}

TEST(MediaAsset, CreateUsesDisplayNameFallbackAndStableIdentity)
{
    const auto id = makeMediaId();

    MediaAssetInfo info;
    info.originalFileName = "clip.mp4";
    info.type = MediaType::Video;
    info.reference = makeReference();
    info.binId = makeBinId();
    info.importedAt = keymist::project::test_support::wallClock();
    info.sourceMetadata.duration =
        keymist::core::types::TimeValue::fromTicks(240000);

    const auto asset = MediaAsset::create(id, info);
    ASSERT_TRUE(asset);
    EXPECT_EQ(asset.value().id(), id);
    EXPECT_EQ(asset.value().displayName(), "clip.mp4");
    EXPECT_TRUE(asset.value().isValid());
}

TEST(MediaAsset, RejectsNilIdentity)
{
    MediaAssetInfo info;
    info.originalFileName = "clip.mp4";
    info.type = MediaType::Video;
    info.reference = makeReference();
    info.binId = makeBinId();

    const auto asset = MediaAsset::create(MediaId{}, info);
    ASSERT_TRUE(asset.hasError());
    EXPECT_EQ(asset.error().code(), ErrorCode::InvalidArgument);
}

TEST(MediaAsset, UpdatesPreserveIdentity)
{
    const auto id = makeMediaId();
    const auto asset = makeAsset(id, makeBinId());

    const auto renamed = asset.withDisplayName("Renamed");
    ASSERT_TRUE(renamed);
    EXPECT_EQ(renamed.value().id(), id);
    EXPECT_EQ(renamed.value().displayName(), "Renamed");

    const auto missing =
        asset.withAvailability(MediaAvailability::Missing);
    ASSERT_TRUE(missing);
    EXPECT_TRUE(missing.value().reference().isMissing());
    EXPECT_EQ(missing.value().id(), id);

    const auto relinked =
        asset.relinked(std::filesystem::path("D:/media/renamed.mp4"));
    ASSERT_TRUE(relinked);
    EXPECT_EQ(relinked.value().id(), id);
    EXPECT_EQ(relinked.value().reference().originalPath(),
              std::filesystem::path("C:/media/sample.mp4"));
    EXPECT_EQ(relinked.value().reference().currentPath(),
              std::filesystem::path("D:/media/renamed.mp4"));
}

TEST(MediaBin, SupportsParentsAndRejectsSelfParent)
{
    const auto root = MediaBin::create("Media", std::nullopt);
    ASSERT_TRUE(root);
    EXPECT_TRUE(root.value().isRoot());

    const auto child = MediaBin::create("Footage", root.value().id());
    ASSERT_TRUE(child);
    EXPECT_FALSE(child.value().isRoot());

    const auto id = makeBinId();
    EXPECT_FALSE(MediaBin::create(id, "Self", id).hasValue());

    const auto renamed = child.value().withName("Clips");
    ASSERT_TRUE(renamed);
    EXPECT_EQ(renamed.value().name(), "Clips");
    EXPECT_EQ(renamed.value().id(), child.value().id());

    EXPECT_FALSE(child.value().withParent(child.value().id()).hasValue());
}

TEST(MediaLibrary, CreatesOneRootAndNestedBins)
{
    auto library = MediaLibrary::create("Media");
    ASSERT_TRUE(library);
    EXPECT_TRUE(library.value().isValid());

    const auto rootId = library.value().rootBinId();
    const auto root = library.value().findBin(rootId);
    ASSERT_NE(root, nullptr);
    EXPECT_TRUE(root->isRoot());

    const auto folder = library.value().addBin("Footage", rootId);
    ASSERT_TRUE(folder);

    const auto child = library.value().addBin("Day 1", folder.value());
    ASSERT_TRUE(child);

    EXPECT_FALSE(library.value().addBin("Orphan", makeBinId()).hasValue());
}

TEST(MediaLibrary, RejectsCyclesRootRemovalAndNonEmptyRemoval)
{
    auto library = MediaLibrary::create("Media");
    ASSERT_TRUE(library);

    const auto rootId = library.value().rootBinId();
    const auto folder = library.value().addBin("Footage", rootId);
    ASSERT_TRUE(folder);
    const auto child = library.value().addBin("Day 1", folder.value());
    ASSERT_TRUE(child);

    EXPECT_FALSE(
        library.value().moveBin(folder.value(), child.value()).hasValue());
    EXPECT_FALSE(
        library.value().moveBin(rootId, folder.value()).hasValue());
    EXPECT_FALSE(library.value().removeBin(rootId).hasValue());
    EXPECT_FALSE(library.value().removeBin(folder.value()).hasValue());

    EXPECT_TRUE(library.value().removeBin(child.value()));
    EXPECT_TRUE(library.value().removeBin(folder.value()));
    EXPECT_TRUE(library.value().isValid());
}

TEST(MediaLibrary, MovesBinsBelowAnotherBin)
{
    auto library = MediaLibrary::create("Media");
    ASSERT_TRUE(library);

    const auto rootId = library.value().rootBinId();
    const auto first = library.value().addBin("First", rootId);
    ASSERT_TRUE(first);
    const auto second = library.value().addBin("Second", rootId);
    ASSERT_TRUE(second);

    EXPECT_TRUE(library.value().moveBin(first.value(), second.value()));
    const auto moved = library.value().findBin(first.value());
    ASSERT_NE(moved, nullptr);
    ASSERT_TRUE(moved->parentId().has_value());
    EXPECT_EQ(*moved->parentId(), second.value());
    EXPECT_EQ(moved->id(), first.value());
}

TEST(MediaLibrary, AssetMembershipAndRelinkPreserveIdentity)
{
    auto library = MediaLibrary::create("Media");
    ASSERT_TRUE(library);

    const auto rootId = library.value().rootBinId();
    const auto folder = library.value().addBin("Footage", rootId);
    ASSERT_TRUE(folder);

    const auto id = makeMediaId();
    EXPECT_TRUE(library.value().addAsset(makeAsset(id, rootId)));
    EXPECT_FALSE(library.value().addAsset(makeAsset(id, rootId)).hasValue());

    const auto *asset = library.value().findAsset(id);
    ASSERT_NE(asset, nullptr);
    EXPECT_EQ(asset->binId(), rootId);

    EXPECT_TRUE(library.value().moveAsset(id, folder.value()));
    ASSERT_NE(library.value().findAsset(id), nullptr);
    EXPECT_EQ(library.value().findAsset(id)->binId(), folder.value());

    EXPECT_TRUE(library.value().renameAsset(id, "Renamed"));
    EXPECT_EQ(library.value().findAsset(id)->displayName(), "Renamed");

    EXPECT_TRUE(library.value().relinkAsset(
        id, std::filesystem::path("D:/media/relinked.mp4")));
    ASSERT_NE(library.value().findAsset(id), nullptr);
    EXPECT_EQ(library.value().findAsset(id)->reference().currentPath(),
              std::filesystem::path("D:/media/relinked.mp4"));
    EXPECT_EQ(library.value().findAsset(id)->id(), id);

    EXPECT_TRUE(library.value().setAssetAvailability(
        id, MediaAvailability::Missing));
    EXPECT_TRUE(library.value().findAsset(id)->reference().isMissing());
    EXPECT_TRUE(library.value().isValid());

    EXPECT_TRUE(library.value().removeAsset(id));
    EXPECT_EQ(library.value().findAsset(id), nullptr);
    EXPECT_FALSE(library.value().removeAsset(id).hasValue());
}

TEST(MediaLibrary, RejectsAssetsInUnknownBins)
{
    auto library = MediaLibrary::create("Media");
    ASSERT_TRUE(library);

    const auto id = makeMediaId();
    const auto asset = makeAsset(id, makeBinId());
    EXPECT_FALSE(library.value().addAsset(asset).hasValue());
}

} // namespace
