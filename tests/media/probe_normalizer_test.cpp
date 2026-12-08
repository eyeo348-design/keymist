#include "ProbeTestSupport.h"

#include "keymist/core/time/Timebase.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/media/MediaTypes.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace keymist::media::probe
{
namespace
{

using test_support::kAnimatedImageJson;
using test_support::kConflictingJson;
using test_support::kDuplicateIndexJson;
using test_support::kImageJson;
using test_support::kMissingFieldsJson;
using test_support::kMixedStreamsJson;
using test_support::kMultiAudioJson;
using test_support::kValidVideoJson;
using test_support::kVfrVideoJson;
using test_support::makeContext;
using test_support::parseMedia;

TEST(ProbeNormalizer, MapsVideoContainerAndStreamMetadata)
{
    const ProbedMedia media = parseMedia(kValidVideoJson);

    EXPECT_EQ(media.category, MediaCategory::Video);
    EXPECT_EQ(media.status, MetadataStatus::Detected);
    EXPECT_FALSE(media.hasWarnings());

    ASSERT_TRUE(media.format.has_value());
    EXPECT_EQ(media.format->identifier(), "mov,mp4,m4a,3gp,3g2,mj2");
    EXPECT_EQ(media.format->displayName(), "QuickTime / MOV");
    ASSERT_TRUE(media.format->fileExtension().has_value());
    EXPECT_EQ(*media.format->fileExtension(), "mp4");

    ASSERT_TRUE(media.duration.has_value());
    EXPECT_EQ(media.duration->ticks(), 2402400);

    ASSERT_EQ(media.streams.size(), 1u);
    const MediaStream &stream = media.streams.front();
    EXPECT_EQ(stream.index, 0u);
    EXPECT_EQ(stream.type, StreamType::Video);
    EXPECT_EQ(stream.status, MetadataStatus::Detected);
    ASSERT_TRUE(stream.codec.has_value());
    EXPECT_EQ(stream.codec->identifier, "h264");
    ASSERT_TRUE(stream.language.has_value());
    EXPECT_EQ(*stream.language, "eng");
    ASSERT_TRUE(stream.title.has_value());
    EXPECT_EQ(*stream.title, "Main");
    ASSERT_TRUE(stream.bitrateBitsPerSecond.has_value());
    EXPECT_EQ(*stream.bitrateBitsPerSecond, 5000000u);

    ASSERT_TRUE(stream.video.has_value());
    const VideoStreamMetadata &video = *stream.video;
    ASSERT_TRUE(video.resolution.has_value());
    EXPECT_EQ(video.resolution->width(), 1920);
    EXPECT_EQ(video.resolution->height(), 1080);

    ASSERT_TRUE(video.nominalFrameRate.has_value());
    EXPECT_EQ(video.nominalFrameRate->framesPerSecond().numerator(), 30000);
    EXPECT_EQ(video.nominalFrameRate->framesPerSecond().denominator(), 1001);
    ASSERT_TRUE(video.averageFrameRate.has_value());
    EXPECT_EQ(video.frameRateMode, core::video::FrameRateMode::Constant);

    ASSERT_TRUE(video.timebase.has_value());
    EXPECT_EQ(video.timebase->secondsPerTick().numerator(), 1);
    EXPECT_EQ(video.timebase->secondsPerTick().denominator(), 1000);

    ASSERT_TRUE(video.scan.has_value());
    EXPECT_TRUE(video.scan->isProgressive());
    ASSERT_TRUE(video.pixelAspectRatio.has_value());
    EXPECT_EQ(video.pixelAspectRatio->numerator(), 1);
    EXPECT_EQ(video.pixelAspectRatio->denominator(), 1);

    ASSERT_TRUE(video.pixelFormat.has_value());
    EXPECT_EQ(*video.pixelFormat, "yuv420p");
    ASSERT_TRUE(video.color.range.has_value());
    EXPECT_EQ(*video.color.range, ColorRange::Limited);
    ASSERT_TRUE(video.color.matrix.has_value());
    EXPECT_EQ(*video.color.matrix, MatrixCoefficients::Bt709);
    ASSERT_TRUE(video.color.colorimetry.has_value());
    EXPECT_EQ(*video.color.colorimetry, core::video::Colorimetry::Bt709);

    ASSERT_TRUE(video.duration.has_value());
    EXPECT_EQ(video.duration->ticks(), 2402400);
}

TEST(ProbeNormalizer, DetectsVariableFrameRate)
{
    const ProbedMedia media = parseMedia(kVfrVideoJson);

    ASSERT_EQ(media.streams.size(), 1u);
    ASSERT_TRUE(media.streams.front().video.has_value());
    EXPECT_EQ(media.streams.front().video->frameRateMode,
              core::video::FrameRateMode::Variable);
}

TEST(ProbeNormalizer, MapsMultipleAudioStreamsAndLayouts)
{
    const ProbedMedia media = parseMedia(kMultiAudioJson);

    EXPECT_EQ(media.category, MediaCategory::Audio);
    EXPECT_EQ(media.status, MetadataStatus::Detected);
    ASSERT_EQ(media.streamCount(StreamType::Audio), 3u);

    const MediaStream &stereo = media.streams[0];
    ASSERT_TRUE(stereo.audio.has_value());
    EXPECT_EQ(stereo.audio->sampleRate->hertz(), 48000);
    ASSERT_TRUE(stereo.audio->channelCount.has_value());
    EXPECT_EQ(*stereo.audio->channelCount, 2u);
    EXPECT_EQ(stereo.audio->channelLayout, ChannelLayout::Stereo);

    const MediaStream &surround = media.streams[1];
    ASSERT_TRUE(surround.audio.has_value());
    ASSERT_TRUE(surround.audio->channelCount.has_value());
    EXPECT_EQ(*surround.audio->channelCount, 6u);
    EXPECT_EQ(surround.audio->channelLayout, ChannelLayout::Layout5_1);
    ASSERT_TRUE(surround.language.has_value());
    EXPECT_EQ(*surround.language, "deu");

    const MediaStream &mono = media.streams[2];
    ASSERT_TRUE(mono.audio.has_value());
    EXPECT_EQ(mono.audio->channelLayout, ChannelLayout::Mono);
    ASSERT_TRUE(mono.audio->bitDepth.has_value());
    EXPECT_EQ(*mono.audio->bitDepth, 16u);
    ASSERT_TRUE(mono.audio->sampleFormat.has_value());
    EXPECT_EQ(*mono.audio->sampleFormat, "s16");
}

TEST(ProbeNormalizer, KeepsEveryStreamTypeAndWarnsAboutUnknownOnes)
{
    const ProbedMedia media = parseMedia(kMixedStreamsJson);

    EXPECT_EQ(media.category, MediaCategory::Video);
    EXPECT_EQ(media.status, MetadataStatus::Partial);
    ASSERT_EQ(media.streams.size(), 5u);
    EXPECT_EQ(media.streamCount(StreamType::Video), 1u);
    EXPECT_EQ(media.streamCount(StreamType::Audio), 1u);
    EXPECT_EQ(media.streamCount(StreamType::Subtitle), 1u);
    EXPECT_EQ(media.streamCount(StreamType::Data), 1u);
    EXPECT_EQ(media.streamCount(StreamType::Unknown), 1u);

    bool unknownWarning = false;

    for (const ProbeWarning &warning : media.warnings)
    {
        if (warning.code == ProbeWarningCode::UnknownStreamType)
        {
            unknownWarning = true;
            EXPECT_EQ(warning.streamIndex.value_or(99u), 4u);
        }
    }

    EXPECT_TRUE(unknownWarning);
}

TEST(ProbeNormalizer, DetectsStaticImage)
{
    ProbeNormalizationContext context = makeContext("C:/media/photo.png");
    const ProbedMedia media = parseMedia(kImageJson, context);

    EXPECT_EQ(media.category, MediaCategory::Image);
    ASSERT_TRUE(media.image.has_value());
    const ImageMetadata &image = *media.image;

    ASSERT_TRUE(image.resolution.has_value());
    EXPECT_EQ(image.resolution->width(), 800);
    EXPECT_EQ(image.resolution->height(), 600);
    EXPECT_EQ(image.alpha, ImageAlpha::Present);
    EXPECT_EQ(image.orientation, ImageOrientation::Rotate90Clockwise);
    EXPECT_EQ(image.animation.status, AnimationStatus::Static);
    ASSERT_TRUE(image.animation.frameCount.has_value());
    EXPECT_EQ(*image.animation.frameCount, 1u);
}

TEST(ProbeNormalizer, DetectsAnimatedImage)
{
    ProbeNormalizationContext context = makeContext("C:/media/animation.gif");
    const ProbedMedia media = parseMedia(kAnimatedImageJson, context);

    EXPECT_EQ(media.category, MediaCategory::Image);
    ASSERT_TRUE(media.image.has_value());
    EXPECT_EQ(media.image->animation.status, AnimationStatus::Animated);
    ASSERT_TRUE(media.image->animation.frameCount.has_value());
    EXPECT_EQ(*media.image->animation.frameCount, 20u);
    ASSERT_TRUE(media.image->animation.duration.has_value());
    EXPECT_EQ(media.image->animation.duration->ticks(), 480000);
}

TEST(ProbeNormalizer, LeavesMissingFieldsAbsentAndMarksPartial)
{
    const ProbedMedia media = parseMedia(kMissingFieldsJson);

    EXPECT_EQ(media.status, MetadataStatus::Partial);
    EXPECT_FALSE(media.format.has_value());
    ASSERT_EQ(media.streams.size(), 1u);

    const MediaStream &stream = media.streams.front();
    EXPECT_EQ(stream.status, MetadataStatus::Partial);
    EXPECT_FALSE(stream.codec.has_value());
    ASSERT_TRUE(stream.video.has_value());
    EXPECT_FALSE(stream.video->resolution.has_value());
    EXPECT_FALSE(stream.video->nominalFrameRate.has_value());
    EXPECT_FALSE(stream.video->averageFrameRate.has_value());
    EXPECT_EQ(stream.video->frameRateMode,
              core::video::FrameRateMode::Unknown);
    EXPECT_FALSE(stream.bitrateBitsPerSecond.has_value());
}

TEST(ProbeNormalizer, IgnoresDuplicateStreamIndexes)
{
    const ProbedMedia media = parseMedia(kDuplicateIndexJson);

    ASSERT_EQ(media.streams.size(), 1u);
    EXPECT_EQ(media.streams.front().type, StreamType::Video);

    bool duplicateWarning = false;

    for (const ProbeWarning &warning : media.warnings)
    {
        if (warning.code == ProbeWarningCode::DuplicateStreamIndex)
        {
            duplicateWarning = true;
        }
    }

    EXPECT_TRUE(duplicateWarning);
}

TEST(ProbeNormalizer, PreservesConflictsAsWarningsInsteadOfGuessing)
{
    const ProbedMedia media = parseMedia(kConflictingJson);

    ASSERT_EQ(media.streams.size(), 2u);

    const MediaStream &video = media.streams[0];
    ASSERT_TRUE(video.video.has_value());
    EXPECT_EQ(video.video->frameRateMode,
              core::video::FrameRateMode::Variable);
    ASSERT_TRUE(video.video->scan.has_value());
    EXPECT_TRUE(video.video->scan->isInterlaced());
    EXPECT_EQ(video.video->scan->fieldOrder(),
              core::video::FieldOrder::TopFieldFirst);

    const MediaStream &audio = media.streams[1];
    ASSERT_TRUE(audio.audio.has_value());
    ASSERT_TRUE(audio.audio->channelCount.has_value());
    EXPECT_EQ(*audio.audio->channelCount, 6u);
    // The reported "stereo" layout contradicts six channels, so the layout is
    // represented as Custom rather than silently truncated to two channels.
    EXPECT_EQ(audio.audio->channelLayout, ChannelLayout::Custom);

    bool inexactTime = false;
    bool layoutWarning = false;

    for (const ProbeWarning &warning : media.warnings)
    {
        inexactTime = inexactTime ||
                      warning.code == ProbeWarningCode::InexactTime;
        layoutWarning =
            layoutWarning || warning.code == ProbeWarningCode::UnsupportedValue;
    }

    EXPECT_TRUE(inexactTime);
    EXPECT_TRUE(layoutWarning);

    ASSERT_TRUE(media.duration.has_value());
    EXPECT_EQ(media.duration->ticks(), 240000);
}

TEST(ProbeNormalizer, UsesLongestStreamDurationWhenContainerDurationIsMissing)
{
    constexpr std::string_view json = R"json({
      "streams": [
        {
          "index": 0,
          "codec_name": "h264",
          "codec_type": "video",
          "width": 320,
          "height": 240,
          "r_frame_rate": "25/1",
          "avg_frame_rate": "25/1",
          "time_base": "1/25",
          "duration": "4.000000",
          "pix_fmt": "yuv420p"
        },
        {
          "index": 1,
          "codec_name": "aac",
          "codec_type": "audio",
          "sample_rate": "48000",
          "channels": 2,
          "channel_layout": "stereo",
          "duration": "5.000000"
        }
      ],
      "format": { "format_name": "matroska,webm" }
    })json";

    const ProbedMedia media = parseMedia(json);

    ASSERT_TRUE(media.duration.has_value());
    EXPECT_EQ(media.duration->ticks(), 1200000);

    bool durationWarning = false;

    for (const ProbeWarning &warning : media.warnings)
    {
        durationWarning =
            durationWarning ||
            warning.code == ProbeWarningCode::DurationFromStream;
    }

    EXPECT_TRUE(durationWarning);
}

TEST(ProbeNormalizer, ConvertsStreamDurationTicksThroughTimebase)
{
    constexpr std::string_view json = R"json({
      "streams": [
        {
          "index": 0,
          "codec_name": "h264",
          "codec_type": "video",
          "width": 640,
          "height": 480,
          "r_frame_rate": "30000/1001",
          "avg_frame_rate": "30000/1001",
          "time_base": "1001/30000",
          "duration_ts": "30030",
          "pix_fmt": "yuv420p"
        }
      ],
      "format": { "format_name": "mp4" }
    })json";

    const ProbedMedia media = parseMedia(json);

    ASSERT_EQ(media.streams.size(), 1u);
    ASSERT_TRUE(media.streams.front().duration.has_value());
    // 30030 ticks at 1001/30000 seconds each is 1002.001 seconds; nearest
    // 1/240000 tick is 240480240.
    EXPECT_EQ(media.streams.front().duration->ticks(), 240480240);
}

TEST(ProbeNormalizer, ConvertsBackendErrorObjectToStructuredFailure)
{
    const auto notFound = normalizeFfprobeJson(
        R"({"error":{"string":"media.mp4: No such file or directory"}})",
        makeContext());

    ASSERT_FALSE(notFound);
    EXPECT_EQ(notFound.error().kind, ProbeFailureKind::FileNotFound);

    const auto corrupt = normalizeFfprobeJson(
        R"({"error":{"string":"media.mp4: Invalid data found when processing input"}})",
        makeContext());

    ASSERT_FALSE(corrupt);
    EXPECT_EQ(corrupt.error().kind, ProbeFailureKind::CorruptMedia);
}

TEST(ProbeNormalizer, RejectsMalformedMissingAndEmptyOutput)
{
    const auto malformed = normalizeFfprobeJson(
        R"({"streams":[})", makeContext());
    ASSERT_FALSE(malformed);
    EXPECT_EQ(malformed.error().kind, ProbeFailureKind::MalformedJson);

    const auto empty = normalizeFfprobeJson("", makeContext());
    ASSERT_FALSE(empty);
    EXPECT_EQ(empty.error().kind, ProbeFailureKind::InvalidOutput);

    const auto notAnObject = normalizeFfprobeJson("[]", makeContext());
    ASSERT_FALSE(notAnObject);
    EXPECT_EQ(notAnObject.error().kind, ProbeFailureKind::InvalidOutput);

    const auto missingStreams =
        normalizeFfprobeJson(R"({"format":{}})", makeContext());
    ASSERT_FALSE(missingStreams);
    EXPECT_EQ(missingStreams.error().kind, ProbeFailureKind::MissingMetadata);

    const auto noStreams = normalizeFfprobeJson(
        R"({"streams":[],"format":{"format_name":"mp4"}})", makeContext());
    ASSERT_FALSE(noStreams);
    EXPECT_EQ(noStreams.error().kind, ProbeFailureKind::NoStreams);
}

TEST(ProbeNormalizer, EnforcesStreamLimit)
{
    ProbeNormalizationContext context = makeContext();
    context.maxStreams = 1;

    const auto result = normalizeFfprobeJson(kMultiAudioJson, context);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().kind, ProbeFailureKind::ResourceExhausted);
}

TEST(ProbeNormalizer, RecordsProvenanceAndFileIdentity)
{
    ProbeNormalizationContext context = makeContext();
    context.backendIdentifier = "probe-test";
    context.backendVersion = "9.9.9";
    context.depth = ProbeDepth::Extended;

    const ProbedMedia media = parseMedia(kValidVideoJson, context);

    EXPECT_EQ(media.provenance.backendIdentifier, "probe-test");
    EXPECT_EQ(media.provenance.backendVersion, "9.9.9");
    EXPECT_EQ(media.provenance.depth, ProbeDepth::Extended);
    ASSERT_TRUE(media.fileIdentity.sizeBytes.has_value());
    EXPECT_EQ(*media.fileIdentity.sizeBytes, 1234u);
}

} // namespace
} // namespace keymist::media::probe
