#include "keymist/media/MediaTypes.h"

#include "keymist/core/types/Ids.h"
#include "keymist/core/video/VideoFormat.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

namespace
{

using keymist::media::AnimationStatus;
using keymist::media::ChannelLayout;
using keymist::media::ColorRange;
using keymist::media::ImageAlpha;
using keymist::media::ImageOrientation;
using keymist::media::MatrixCoefficients;
using keymist::media::MediaAvailability;
using keymist::media::MediaCategory;
using keymist::media::MediaSourceType;
using keymist::media::MetadataStatus;
using keymist::media::StreamType;
using keymist::media::channelCountForLayout;
using keymist::media::isChannelLayoutCompatible;
using keymist::media::isKnownAnimationStatus;
using keymist::media::isKnownChannelLayout;
using keymist::media::isKnownColorRange;
using keymist::media::isKnownImageAlpha;
using keymist::media::isKnownImageOrientation;
using keymist::media::isKnownMatrixCoefficients;
using keymist::media::isKnownMediaAvailability;
using keymist::media::isKnownMediaCategory;
using keymist::media::isKnownMediaSourceType;
using keymist::media::isKnownMetadataStatus;
using keymist::media::isKnownStreamType;
using keymist::media::isMediaUsable;
using keymist::media::isValidMetadataText;
using keymist::media::kMaxMetadataTextLength;
using keymist::media::requiresMediaAttention;

TEST(MediaTypes, CategoryFormsCoverEveryValue)
{
    EXPECT_EQ(toString(MediaCategory::Video), "Video");
    EXPECT_EQ(toString(MediaCategory::Audio), "Audio");
    EXPECT_EQ(toString(MediaCategory::Image), "Image");
    EXPECT_EQ(toString(MediaCategory::Other), "Other");
    EXPECT_EQ(toString(MediaCategory::Unknown), "Unknown");

    EXPECT_TRUE(isKnownMediaCategory(MediaCategory::Video));
    EXPECT_TRUE(isKnownMediaCategory(MediaCategory::Unknown));
}

TEST(MediaTypes, SourceTypeFormsCoverEveryValue)
{
    EXPECT_EQ(toString(MediaSourceType::LocalFile), "LocalFile");
    EXPECT_EQ(toString(MediaSourceType::ImageSequence), "ImageSequence");
    EXPECT_EQ(toString(MediaSourceType::Generated), "Generated");
    EXPECT_EQ(toString(MediaSourceType::Unknown), "Unknown");

    EXPECT_TRUE(isKnownMediaSourceType(MediaSourceType::LocalFile));
    EXPECT_TRUE(isKnownMediaSourceType(MediaSourceType::Unknown));
}

TEST(MediaTypes, AvailabilityFormsCoverEveryValue)
{
    EXPECT_EQ(toString(MediaAvailability::Unknown), "Unknown");
    EXPECT_EQ(toString(MediaAvailability::Unverified), "Unverified");
    EXPECT_EQ(toString(MediaAvailability::Available), "Available");
    EXPECT_EQ(toString(MediaAvailability::Missing), "Missing");
    EXPECT_EQ(toString(MediaAvailability::Offline), "Offline");
    EXPECT_EQ(toString(MediaAvailability::Unreadable), "Unreadable");
    EXPECT_EQ(toString(MediaAvailability::Unsupported), "Unsupported");

    EXPECT_TRUE(isKnownMediaAvailability(MediaAvailability::Unknown));
    EXPECT_TRUE(isKnownMediaAvailability(MediaAvailability::Unsupported));
}

TEST(MediaTypes, UsabilityIsSeparateFromAttention)
{
    EXPECT_TRUE(isMediaUsable(MediaAvailability::Available));
    EXPECT_FALSE(isMediaUsable(MediaAvailability::Unverified));
    EXPECT_FALSE(isMediaUsable(MediaAvailability::Missing));
    EXPECT_FALSE(isMediaUsable(MediaAvailability::Unknown));

    EXPECT_FALSE(requiresMediaAttention(MediaAvailability::Unknown));
    EXPECT_FALSE(requiresMediaAttention(MediaAvailability::Unverified));
    EXPECT_FALSE(requiresMediaAttention(MediaAvailability::Available));
    EXPECT_TRUE(requiresMediaAttention(MediaAvailability::Missing));
    EXPECT_TRUE(requiresMediaAttention(MediaAvailability::Offline));
    EXPECT_TRUE(requiresMediaAttention(MediaAvailability::Unreadable));
    EXPECT_TRUE(requiresMediaAttention(MediaAvailability::Unsupported));
}

TEST(MediaTypes, StreamTypeFormsCoverEveryValue)
{
    EXPECT_EQ(toString(StreamType::Video), "Video");
    EXPECT_EQ(toString(StreamType::Audio), "Audio");
    EXPECT_EQ(toString(StreamType::Subtitle), "Subtitle");
    EXPECT_EQ(toString(StreamType::Data), "Data");
    EXPECT_EQ(toString(StreamType::Unknown), "Unknown");

    EXPECT_TRUE(isKnownStreamType(StreamType::Video));
    EXPECT_TRUE(isKnownStreamType(StreamType::Unknown));
}

TEST(MediaTypes, MetadataStatusFormsCoverEveryValue)
{
    EXPECT_EQ(toString(MetadataStatus::Unknown), "Unknown");
    EXPECT_EQ(toString(MetadataStatus::NotAnalyzed), "NotAnalyzed");
    EXPECT_EQ(toString(MetadataStatus::Partial), "Partial");
    EXPECT_EQ(toString(MetadataStatus::Detected), "Detected");
    EXPECT_EQ(toString(MetadataStatus::Failed), "Failed");
    EXPECT_EQ(toString(MetadataStatus::Unavailable), "Unavailable");

    EXPECT_TRUE(isKnownMetadataStatus(MetadataStatus::Unknown));
    EXPECT_TRUE(isKnownMetadataStatus(MetadataStatus::Failed));
    EXPECT_TRUE(isKnownMetadataStatus(MetadataStatus::Unavailable));
}

TEST(MediaTypes, ColorAndImageFormsCoverEveryValue)
{
    EXPECT_EQ(keymist::core::video::toString(
                  keymist::core::video::Colorimetry::Bt709),
              "BT.709");
    EXPECT_EQ(toString(MatrixCoefficients::Identity), "Identity");
    EXPECT_EQ(toString(ColorRange::Full), "Full");
    EXPECT_EQ(toString(ImageAlpha::Present), "Present");
    EXPECT_EQ(toString(ImageOrientation::Rotate90Clockwise),
              "Rotate90Clockwise");
    EXPECT_EQ(toString(AnimationStatus::Animated), "Animated");

    EXPECT_TRUE(keymist::core::video::isKnownColorimetry(
        keymist::core::video::Colorimetry::Bt2020));
    EXPECT_TRUE(isKnownMatrixCoefficients(MatrixCoefficients::Bt601));
    EXPECT_TRUE(isKnownColorRange(ColorRange::Limited));
    EXPECT_TRUE(isKnownImageAlpha(ImageAlpha::None));
    EXPECT_TRUE(isKnownImageOrientation(ImageOrientation::Normal));
    EXPECT_TRUE(isKnownAnimationStatus(AnimationStatus::Static));
}

TEST(MediaTypes, ChannelLayoutsMapToExpectedCounts)
{
    EXPECT_EQ(channelCountForLayout(ChannelLayout::Mono), 1);
    EXPECT_EQ(channelCountForLayout(ChannelLayout::Stereo), 2);
    EXPECT_EQ(channelCountForLayout(ChannelLayout::Layout2_1), 3);
    EXPECT_EQ(channelCountForLayout(ChannelLayout::Layout5_1), 6);
    EXPECT_EQ(channelCountForLayout(ChannelLayout::Layout7_1), 8);
    EXPECT_FALSE(channelCountForLayout(ChannelLayout::Custom).has_value());
    EXPECT_FALSE(channelCountForLayout(ChannelLayout::Unknown).has_value());

    EXPECT_TRUE(isKnownChannelLayout(ChannelLayout::Layout5_1));
    EXPECT_FALSE(isChannelLayoutCompatible(ChannelLayout::Stereo, 1));
    EXPECT_TRUE(isChannelLayoutCompatible(ChannelLayout::Stereo, 2));
    EXPECT_TRUE(isChannelLayoutCompatible(ChannelLayout::Custom, 4));
    EXPECT_FALSE(isChannelLayoutCompatible(ChannelLayout::Custom, 0));
}

TEST(MediaTypes, MetadataTextIsBoundedAndControlFree)
{
    EXPECT_TRUE(isValidMetadataText("H.264"));
    EXPECT_TRUE(isValidMetadataText(std::string(kMaxMetadataTextLength, 'a')));
    EXPECT_FALSE(isValidMetadataText(""));
    EXPECT_FALSE(
        isValidMetadataText(std::string(kMaxMetadataTextLength + 1, 'a')));
    EXPECT_FALSE(isValidMetadataText("line\nbreak"));
    EXPECT_FALSE(isValidMetadataText(std::string("nul\0text", 8)));
}

TEST(MediaTypes, MediaSourceIdentityIsStableAndDistinct)
{
    const auto first = keymist::core::types::MediaSourceId::generate();
    const auto second = keymist::core::types::MediaSourceId::generate();

    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    EXPECT_NE(first.value(), second.value());
    EXPECT_TRUE(first.value().isValid());

    const auto roundTrip =
        keymist::core::types::MediaSourceId::fromUuid(first.value().uuid());
    ASSERT_TRUE(roundTrip);
    EXPECT_EQ(roundTrip.value(), first.value());
}

} // namespace
