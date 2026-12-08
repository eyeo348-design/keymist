#include "ProjectTestSupport.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/project/MediaAsset.h"
#include "keymist/project/MediaBin.h"
#include "keymist/project/MediaLibrary.h"

#include <gtest/gtest.h>

#include <string>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::MediaId;
using keymist::core::types::MediaSourceId;
using keymist::project::MediaAsset;
using keymist::project::MediaAssetInfo;
using keymist::project::MediaBin;
using keymist::project::MediaLibrary;
using keymist::project::test_support::makeAsset;
using keymist::project::test_support::makeBinId;
using keymist::project::test_support::makeMediaId;
using keymist::project::test_support::makeMediaSourceId;

TEST(MediaAsset, ReferencesAStableMediaSource)
{
    const auto id = makeMediaId();
    const auto sourceId = makeMediaSourceId();

    MediaAssetInfo info;
    info.sourceId = sourceId;
    info.displayName = "Clip";
    info.binId = makeBinId();
    info.importedAt = keymist::project::test_support::wallClock();

    const auto asset = MediaAsset::create(id, info);
    ASSERT_TRUE(asset);
    EXPECT_EQ(asset.value().id(), id);
    EXPECT_EQ(asset.value().sourceId(), sourceId);
    EXPECT_EQ(asset.value().displayName(), "Clip");
    EXPECT_TRUE(asset.value().isValid());
}

TEST(MediaAsset, RejectsNilOrMissingIdentities)
{
    MediaAssetInfo info;
    info.sourceId = makeMediaSourceId();
    info.displayName = "Clip";
    info.binId = makeBinId();

    const auto nilMedia = MediaAsset::create(MediaId{}, info);
    ASSERT_TRUE(nilMedia.hasError());
    EXPECT_EQ(nilMedia.error().code(), ErrorCode::InvalidArgument);

    info.sourceId = MediaSourceId{};
    const auto nilSource = MediaAsset::create(makeMediaId(), info);
    ASSERT_TRUE(nilSource.hasError());
    EXPECT_EQ(nilSource.error().code(), ErrorCode::InvalidArgument);

    info.sourceId = makeMediaSourceId();
    info.binId = keymist::core::types::MediaBinId{};
    const auto nilBin = MediaAsset::create(makeMediaId(), info);
    ASSERT_TRUE(nilBin.hasError());
}

TEST(MediaAsset, UpdatesPreserveIdentityAndSourceReference)
{
    const auto id = makeMediaId();
    const auto sourceId = makeMediaSourceId();
    const auto asset = makeAsset(id, makeBinId(), sourceId);

    const auto renamed = asset.withDisplayName("Renamed");
    ASSERT_TRUE(renamed);
    EXPECT_EQ(renamed.value().id(), id);
    EXPECT_EQ(renamed.value().sourceId(), sourceId);
    EXPECT_EQ(renamed.value().displayName(), "Renamed");

    const auto moved = asset.withBin(makeBinId());
    ASSERT_TRUE(moved);
    EXPECT_EQ(moved.value().id(), id);
    EXPECT_EQ(moved.value().sourceId(), sourceId);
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

TEST(MediaLibrary, AssetMembershipPreservesIdentity)
{
    auto library = MediaLibrary::create("Media");
    ASSERT_TRUE(library);

    const auto rootId = library.value().rootBinId();
    const auto folder = library.value().addBin("Footage", rootId);
    ASSERT_TRUE(folder);

    const auto id = makeMediaId();
    const auto sourceId = makeMediaSourceId();
    EXPECT_TRUE(library.value().addAsset(makeAsset(id, rootId, sourceId)));
    EXPECT_FALSE(
        library.value().addAsset(makeAsset(id, rootId, sourceId)).hasValue());

    const auto *asset = library.value().findAsset(id);
    ASSERT_NE(asset, nullptr);
    EXPECT_EQ(asset->binId(), rootId);
    EXPECT_EQ(asset->sourceId(), sourceId);

    EXPECT_TRUE(library.value().moveAsset(id, folder.value()));
    ASSERT_NE(library.value().findAsset(id), nullptr);
    EXPECT_EQ(library.value().findAsset(id)->binId(), folder.value());

    EXPECT_TRUE(library.value().renameAsset(id, "Renamed"));
    EXPECT_EQ(library.value().findAsset(id)->displayName(), "Renamed");
    EXPECT_EQ(library.value().findAsset(id)->sourceId(), sourceId);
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
    const auto asset = makeAsset(id, makeBinId(), makeMediaSourceId());
    EXPECT_FALSE(library.value().addAsset(asset).hasValue());
}

} // namespace
