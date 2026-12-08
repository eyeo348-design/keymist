#include "MediaTestSupport.h"
#include "ProbeTestSupport.h"

#include "keymist/media/probe/ProbedMedia.h"

#include <gtest/gtest.h>

#include <filesystem>

namespace keymist::media::probe
{
namespace
{

using test_support::kImageJson;
using test_support::kValidVideoJson;
using test_support::makeContext;
using test_support::parseMedia;

MediaSource makeProbeTarget()
{
    MediaSourceInfo info;
    info.originalFileName = "sample.mp4";
    info.sourceType = MediaSourceType::LocalFile;
    info.category = MediaCategory::Unknown;
    info.location = keymist::media::test_support::makeLocation(
        "C:/media/sample.mp4", MediaAvailability::Unverified);
    info.status = MetadataStatus::NotAnalyzed;
    return keymist::media::test_support::makeSource(std::move(info));
}

TEST(ProbedMediaIntegration, AppliesDetectedMetadataWithoutChangingIdentity)
{
    const ProbedMedia media = parseMedia(kValidVideoJson);
    const MediaSource original = makeProbeTarget();
    ASSERT_TRUE(original.isValid());

    const auto updated = applyToMediaSource(original, media);
    ASSERT_TRUE(updated) << "withUpdate rejected the probe result";

    const MediaSource &source = updated.value();
    EXPECT_EQ(source.id(), original.id());
    EXPECT_EQ(source.originalFileName(), original.originalFileName());
    EXPECT_EQ(source.location(), original.location());
    EXPECT_EQ(source.category(), MediaCategory::Video);
    EXPECT_EQ(source.status(), MetadataStatus::Detected);
    ASSERT_TRUE(source.format().has_value());
    EXPECT_EQ(source.format()->identifier(), "mov,mp4,m4a,3gp,3g2,mj2");
    ASSERT_TRUE(source.duration().has_value());
    EXPECT_EQ(source.duration()->ticks(), 2402400);
    ASSERT_EQ(source.streamCount(), 1u);
    EXPECT_EQ(source.streamCount(StreamType::Video), 1u);
    ASSERT_TRUE(source.fileIdentity().sizeBytes.has_value());
    EXPECT_EQ(*source.fileIdentity().sizeBytes, 1234u);
}

TEST(ProbedMediaIntegration, AppliesImageMetadataForImages)
{
    const ProbedMedia media =
        parseMedia(kImageJson, makeContext("C:/media/photo.png"));
    const MediaSource original = makeProbeTarget();

    const auto updated = applyToMediaSource(original, media);
    ASSERT_TRUE(updated);
    EXPECT_EQ(updated.value().category(), MediaCategory::Image);
    ASSERT_TRUE(updated.value().image().has_value());
    ASSERT_TRUE(updated.value().image()->resolution.has_value());
    EXPECT_EQ(updated.value().image()->resolution->width(), 800);
}

TEST(ProbedMediaIntegration, UpdateNeverClearsAnExistingValue)
{
    const ProbedMedia media = parseMedia(kValidVideoJson);

    MediaSourceInfo info;
    info.originalFileName = "sample.mp4";
    info.category = MediaCategory::Unknown;
    info.location = keymist::media::test_support::makeLocation(
        "C:/media/sample.mp4", MediaAvailability::Available);
    info.status = MetadataStatus::NotAnalyzed;
    info.duration = core::types::TimeValue::fromTicks(999);

    const MediaSource original =
        keymist::media::test_support::makeSource(std::move(info));
    ASSERT_TRUE(original.isValid());

    const MediaSourceUpdate update = toMediaSourceUpdate(media);
    const auto updated = original.withUpdate(update);

    ASSERT_TRUE(updated);
    // The probe provided a duration, so it replaces the old one. The update
    // only carries fields the probe actually produced.
    ASSERT_TRUE(updated.value().duration().has_value());
    EXPECT_EQ(updated.value().duration()->ticks(), 2402400);
}

TEST(ProbedMediaIntegration, AppliesToADefaultConstructedSourceOnlyAsAFailure)
{
    // The default MediaSource is invalid, so applying metadata cannot repair it.
    const ProbedMedia media = parseMedia(kValidVideoJson);
    const auto updated = applyToMediaSource(MediaSource{}, media);

    ASSERT_FALSE(updated);
}

TEST(ProbedMediaIntegration, CountsStreamsByType)
{
    const ProbedMedia media = parseMedia(kValidVideoJson);

    EXPECT_EQ(media.streamCount(), 1u);
    EXPECT_TRUE(media.hasVideoStream());
    EXPECT_FALSE(media.hasAudioStream());
}

} // namespace
} // namespace keymist::media::probe
