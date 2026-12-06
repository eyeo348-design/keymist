#include "keymist/core/video/VideoPreset.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/types/Ids.h"
#include "keymist/core/uuid/Uuid.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/core/video/VideoResolution.h"
#include "keymist/core/video/VideoStandards.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::VideoPresetId;
using keymist::core::video::CustomVideoPreset;
using keymist::core::video::findVideoProfile;
using keymist::core::video::isValidPresetName;
using keymist::core::video::kMaxPresetNameLength;
using keymist::core::video::validatePresetName;
using keymist::core::video::VideoFormat;
using keymist::core::video::VideoPresetLibrary;

VideoPresetId fixedId(std::string_view text)
{
    const auto uuid = keymist::core::uuid::Uuid::parse(text);
    EXPECT_TRUE(uuid);

    const auto id = VideoPresetId::fromUuid(
        uuid.valueOr(keymist::core::uuid::Uuid{}));
    EXPECT_TRUE(id);
    return id.valueOr(VideoPresetId{});
}

CustomVideoPreset storedPreset(std::string_view idText, std::string name,
                               VideoFormat format)
{
    const auto preset =
        CustomVideoPreset::fromStored(fixedId(idText), std::move(name), format);
    EXPECT_TRUE(preset);
    return preset.value();
}

TEST(CustomVideoPresetTests, AcceptsValidDisplayNames)
{
    EXPECT_TRUE(isValidPresetName("My YouTube Preset"));
    EXPECT_TRUE(isValidPresetName("Instagram Reels"));
    EXPECT_TRUE(isValidPresetName("TikTok 60 FPS"));
    EXPECT_TRUE(isValidPresetName("Custom Cinematic"));
    EXPECT_TRUE(isValidPresetName("Personal Editing Profile"));
    EXPECT_TRUE(validatePresetName("My Preset"));
}

TEST(CustomVideoPresetTests, RejectsInvalidDisplayNames)
{
    const std::string tooLong(kMaxPresetNameLength + 1, 'a');

    EXPECT_FALSE(isValidPresetName(""));
    EXPECT_FALSE(isValidPresetName(tooLong));
    EXPECT_FALSE(isValidPresetName(" leading"));
    EXPECT_FALSE(isValidPresetName("trailing "));
    EXPECT_FALSE(isValidPresetName("line\nbreak"));
    EXPECT_FALSE(isValidPresetName("   "));
    EXPECT_FALSE(isValidPresetName("\t"));

    EXPECT_FALSE(validatePresetName(""));
    EXPECT_FALSE(validatePresetName(tooLong));
    EXPECT_FALSE(validatePresetName(" leading"));
    EXPECT_FALSE(validatePresetName("trailing "));
    EXPECT_FALSE(validatePresetName("line\nbreak"));
    EXPECT_FALSE(validatePresetName("   "));
}

TEST(CustomVideoPresetTests, CreatesPresetWithGeneratedIdentity)
{
    const auto preset = CustomVideoPreset::create(
        "My YouTube Preset", VideoFormat::defaultHd1080p30());

    ASSERT_TRUE(preset);
    EXPECT_TRUE(preset.value().isValid());
    EXPECT_TRUE(preset.value().id().isValid());
    EXPECT_EQ(preset.value().name(), "My YouTube Preset");
    EXPECT_EQ(preset.value().format(), VideoFormat::defaultHd1080p30());
}

TEST(CustomVideoPresetTests, GeneratesDistinctIdentities)
{
    const auto first = CustomVideoPreset::create(
        "Preset", VideoFormat::defaultHd1080p30());
    const auto second = CustomVideoPreset::create(
        "Preset", VideoFormat::defaultHd1080p30());

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    EXPECT_NE(first.value().id(), second.value().id());
    EXPECT_FALSE(first.value().sameIdentity(second.value()));
    EXPECT_TRUE(first.value().hasSameConfiguration(second.value()));
}

TEST(CustomVideoPresetTests, RejectsInvalidCreationInput)
{
    const auto emptyName = CustomVideoPreset::create(
        "", VideoFormat::defaultHd1080p30());
    const auto invalidFormat =
        CustomVideoPreset::create("Preset", VideoFormat{});

    ASSERT_FALSE(emptyName);
    EXPECT_EQ(emptyName.error().code(), ErrorCode::InvalidArgument);
    ASSERT_FALSE(invalidFormat);
    EXPECT_EQ(invalidFormat.error().code(), ErrorCode::InvalidArgument);
}

TEST(CustomVideoPresetTests, ReconstructsPresetWithStoredIdentity)
{
    const VideoPresetId id = fixedId(
        "018f4f5e-7a3b-7c4d-8e9f-0123456789ab");
    const auto preset = CustomVideoPreset::fromStored(
        id, "Stored Preset", VideoFormat::defaultHd1080p30());

    ASSERT_TRUE(preset);
    EXPECT_TRUE(preset.value().isValid());
    EXPECT_EQ(preset.value().id(), id);
    EXPECT_EQ(preset.value().name(), "Stored Preset");
}

TEST(CustomVideoPresetTests, RejectsNilStoredIdentity)
{
    const auto preset = CustomVideoPreset::fromStored(
        VideoPresetId{}, "Preset", VideoFormat::defaultHd1080p30());

    ASSERT_FALSE(preset);
    EXPECT_EQ(preset.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoPresetLibraryTests, AddsFindsAndRemovesPreset)
{
    VideoPresetLibrary library;
    const auto preset = CustomVideoPreset::create(
        "My YouTube Preset", VideoFormat::defaultHd1080p30());
    ASSERT_TRUE(preset);

    ASSERT_TRUE(library.add(preset.value()));
    EXPECT_EQ(library.size(), 1U);
    ASSERT_NE(library.find(preset.value().id()), nullptr);
    EXPECT_EQ(library.find(preset.value().id())->name(), "My YouTube Preset");
    EXPECT_EQ(library.findByName("My YouTube Preset").size(), 1U);

    ASSERT_TRUE(library.remove(preset.value().id()));
    EXPECT_EQ(library.size(), 0U);
    EXPECT_EQ(library.find(preset.value().id()), nullptr);
}

TEST(VideoPresetLibraryTests, RejectsDuplicateIdentities)
{
    VideoPresetLibrary library;
    const VideoPresetId id = fixedId(
        "018f4f5e-7a3b-7c4d-8e9f-0123456789ab");

    const auto first = storedPreset(
        "018f4f5e-7a3b-7c4d-8e9f-0123456789ab", "First",
        VideoFormat::defaultHd1080p30());
    const auto second = storedPreset(
        "018f4f5e-7a3b-7c4d-8e9f-0123456789ab", "Second",
        VideoFormat::defaultHd1080p30());

    ASSERT_TRUE(library.add(first));
    const auto duplicate = library.add(second);

    ASSERT_FALSE(duplicate);
    EXPECT_EQ(duplicate.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(library.size(), 1U);
    ASSERT_NE(library.find(id), nullptr);
    EXPECT_EQ(library.find(id)->name(), "First");
}

TEST(VideoPresetLibraryTests, AllowsDuplicateNamesWithoutOverwriting)
{
    VideoPresetLibrary library;

    const auto first = storedPreset(
        "018f4f5e-7a3b-7c4d-8e9f-0123456789ab", "Shared Name",
        VideoFormat::defaultHd1080p30());
    const auto second = storedPreset(
        "018f4f5e-7a3b-7c4d-8e9f-0123456789ac", "Shared Name",
        VideoFormat::defaultHd1080p30());

    ASSERT_TRUE(library.add(first));
    ASSERT_TRUE(library.add(second));

    EXPECT_EQ(library.size(), 2U);
    EXPECT_EQ(library.findByName("Shared Name").size(), 2U);
    EXPECT_NE(first.id(), second.id());
}

TEST(VideoPresetLibraryTests, RenamesPresetAndRejectsInvalidInput)
{
    VideoPresetLibrary library;
    const auto preset = CustomVideoPreset::create(
        "Old Name", VideoFormat::defaultHd1080p30());
    ASSERT_TRUE(preset);
    ASSERT_TRUE(library.add(preset.value()));

    ASSERT_TRUE(library.rename(preset.value().id(), "New Name"));
    EXPECT_EQ(library.find(preset.value().id())->name(), "New Name");
    EXPECT_TRUE(library.findByName("Old Name").empty());
    EXPECT_EQ(library.findByName("New Name").size(), 1U);

    const auto invalidName =
        library.rename(preset.value().id(), " ");
    ASSERT_FALSE(invalidName);
    EXPECT_EQ(invalidName.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(library.find(preset.value().id())->name(), "New Name");

    const auto unknown = library.rename(
        fixedId("018f4f5e-7a3b-7c4d-8e9f-0123456789ac"), "Other");
    ASSERT_FALSE(unknown);
    EXPECT_EQ(unknown.error().code(), ErrorCode::InvalidArgument);
}

TEST(VideoPresetLibraryTests, RejectsRemovingUnknownIdentity)
{
    VideoPresetLibrary library;

    const auto removed = library.remove(
        fixedId("018f4f5e-7a3b-7c4d-8e9f-0123456789ab"));

    ASSERT_FALSE(removed);
    EXPECT_EQ(removed.error().code(), ErrorCode::InvalidArgument);
}

TEST(CustomVideoPresetTests, SeparatesIdentityFromConfiguration)
{
    const auto first = CustomVideoPreset::create(
        "Same Name", VideoFormat::defaultHd1080p30());
    const auto second = CustomVideoPreset::create(
        "Same Name", VideoFormat::defaultHd1080p30());
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    EXPECT_FALSE(first.value().sameIdentity(second.value()));
    EXPECT_TRUE(first.value().hasSameConfiguration(second.value()));

    const auto reloaded = storedPreset(
        first.value().id().toString(), "Same Name",
        VideoFormat::defaultHd1080p30());

    EXPECT_TRUE(first.value().sameIdentity(reloaded));
    EXPECT_TRUE(first.value().hasSameConfiguration(reloaded));
}

TEST(VideoPresetLibraryTests, DoesNotModifyBuiltInProfiles)
{
    const auto *profile = findVideoProfile("hd_1080p_30_bt709");
    ASSERT_NE(profile, nullptr);
    const VideoFormat builtInFormat = profile->format;

    VideoPresetLibrary library;
    const auto custom = CustomVideoPreset::create(
        "Full HD 1080p30 (BT.709)", builtInFormat);
    ASSERT_TRUE(custom);
    ASSERT_TRUE(library.add(custom.value()));

    const auto *after = findVideoProfile("hd_1080p_30_bt709");
    ASSERT_NE(after, nullptr);
    EXPECT_EQ(after->format, builtInFormat);
    EXPECT_EQ(after->displayName, "Full HD 1080p30 (BT.709)");

    EXPECT_EQ(library.findByName("Full HD 1080p30 (BT.709)").size(), 1U);
    EXPECT_EQ(library.size(), 1U);
}

} // namespace
