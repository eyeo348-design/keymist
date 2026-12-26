#include "ProbeTestSupport.h"

#include "TemporaryDirectory.h"

#include "keymist/core/time/FrameRate.h"
#include "keymist/core/time/SampleRate.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/video/ScanMode.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/media/ffmpeg/FfmpegRuntime.h"
#include "keymist/media/probe/FfmpegBackend.h"
#include "keymist/media/probe/ProbeService.h"

#include <gtest/gtest.h>

#ifdef KEYMIST_HAS_FFMPEG
extern "C"
{
#include <libavutil/error.h>
}
#endif

#include <cerrno>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace keymist::media::probe
{
namespace
{

using keymist::media::ffmpeg::Availability;
using keymist::media::ffmpeg::ErrorCategory;
using keymist::media::ffmpeg::LibraryInfo;
using keymist::media::ffmpeg::RuntimeInfo;

std::filesystem::path fixture(std::string_view name)
{
    return std::filesystem::path(KEYMIST_FFMPEG_FIXTURE_DIR) /
           std::filesystem::path(std::string(name));
}

ProbeResult probeFixtureWithService(const std::string &name,
                                    const ProbeOptions &options = {},
                                    std::string *backendVersion = nullptr)
{
    auto backend = std::make_unique<FfmpegBackend>();

    if (backendVersion != nullptr)
    {
        *backendVersion = backend->version();
    }

    ProbeService service(std::move(backend));
    return service.probeOne(fixture(name), options);
}

bool failureKindIsOneOf(ProbeFailureKind kind,
                        std::initializer_list<ProbeFailureKind> allowed)
{
    for (const ProbeFailureKind candidate : allowed)
    {
        if (kind == candidate)
        {
            return true;
        }
    }

    return false;
}

bool rationalEquals(const core::types::Rational &value,
                    std::int32_t numerator, std::int32_t denominator)
{
    return value.numerator() == numerator &&
           value.denominator() == denominator;
}

#ifdef KEYMIST_HAS_FFMPEG
TEST(FfmpegRuntime, ReportsLinkedVersionLibrariesAndAvailability)
{
    const RuntimeInfo info = ffmpeg::runtimeInfo();

    EXPECT_TRUE(info.compiledIn);
    EXPECT_TRUE(info.available);
    EXPECT_EQ(info.availability, Availability::Available);
    EXPECT_TRUE(info.loggingInitialized);
    EXPECT_FALSE(info.version.empty());
    EXPECT_FALSE(info.status.empty());
    EXPECT_TRUE(ffmpeg::ensureRuntimeInitialized());

    ASSERT_EQ(info.libraries.size(), 3u);

    const std::vector<std::string> expectedNames{
        "libavutil", "libavcodec", "libavformat"};
    for (std::size_t index = 0; index < info.libraries.size(); ++index)
    {
        const LibraryInfo &library = info.libraries[index];
        EXPECT_EQ(library.name, expectedNames[index]);
        EXPECT_FALSE(library.version.empty());
        EXPECT_EQ(library.runtimeMajor, library.compileTimeMajor);
    }

    // Repeated snapshots are stable and safe to call concurrently.
    const RuntimeInfo second = ffmpeg::runtimeInfo();
    EXPECT_EQ(second.version, info.version);
    EXPECT_EQ(second.libraries, info.libraries);
}

TEST(FfmpegRuntime, ClassifiesAndDescribesFfmpegErrors)
{
    EXPECT_EQ(ffmpeg::classifyError(0), ErrorCategory::None);
    EXPECT_EQ(ffmpeg::describeError(0), "no error");

    EXPECT_EQ(ffmpeg::classifyError(AVERROR(ENOENT)),
              ErrorCategory::FileAccess);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR(EACCES)),
              ErrorCategory::FileAccess);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR(EIO)), ErrorCategory::FileAccess);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR(EINVAL)),
              ErrorCategory::InvalidMedia);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR(ENOMEM)),
              ErrorCategory::ResourceExhausted);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR_DEMUXER_NOT_FOUND),
              ErrorCategory::UnsupportedFormat);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR_DECODER_NOT_FOUND),
              ErrorCategory::UnsupportedCodec);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR_INVALIDDATA),
              ErrorCategory::CorruptMedia);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR_EOF), ErrorCategory::EndOfFile);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR_EXIT), ErrorCategory::Cancelled);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR(ETIMEDOUT)),
              ErrorCategory::Timeout);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR_BUG), ErrorCategory::Internal);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR_UNKNOWN), ErrorCategory::Internal);
    EXPECT_EQ(ffmpeg::classifyError(AVERROR(ERANGE)),
              ErrorCategory::Unknown);

    const int missingCode = AVERROR(ENOENT);
    char reference[AV_ERROR_MAX_STRING_SIZE] = {};
    ASSERT_GE(av_strerror(missingCode, reference, sizeof(reference)), 0);
    EXPECT_EQ(ffmpeg::describeError(missingCode), std::string(reference));

    EXPECT_FALSE(ffmpeg::describeError(AVERROR(ENOMEM)).empty());
    EXPECT_NE(ffmpeg::describeError(AVERROR(ENOMEM)).find("memory"),
              std::string::npos);
}

TEST(FfmpegBackend, ReportsStableIdentifierAndRuntimeVersion)
{
    FfmpegBackend backend;

    EXPECT_EQ(backend.identifier(), "ffmpeg");

    const std::string first = backend.version();
    const std::string second = backend.version();

    EXPECT_EQ(first, second);
    EXPECT_FALSE(first.empty());
    EXPECT_NE(first, "unavailable");
    EXPECT_NE(first, "unknown");
    EXPECT_EQ(first.find('\n'), std::string::npos);
}

TEST(FfmpegBackend, ProbesVideoOnlyMp4ThroughService)
{
    std::string backendVersion;
    const ProbeResult result =
        probeFixtureWithService("video_only.mp4", {}, &backendVersion);

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    EXPECT_EQ(media.category, MediaCategory::Video);
    EXPECT_EQ(media.status, MetadataStatus::Detected);
    EXPECT_FALSE(media.hasWarnings());
    EXPECT_EQ(media.provenance.backendIdentifier, "ffmpeg");
    EXPECT_EQ(media.provenance.backendVersion, backendVersion);
    EXPECT_EQ(media.provenance.depth, ProbeDepth::Basic);

    ASSERT_TRUE(media.format.has_value());
    EXPECT_EQ(media.format->identifier(), "mov,mp4,m4a,3gp,3g2,mj2");
    EXPECT_FALSE(media.format->displayName().empty());
    ASSERT_TRUE(media.format->fileExtension().has_value());
    EXPECT_EQ(*media.format->fileExtension(), "mp4");

    ASSERT_TRUE(media.duration.has_value());
    EXPECT_EQ(media.duration->ticks(), 240000);
    EXPECT_EQ(media.streamCount(), 1u);
    EXPECT_TRUE(media.hasVideoStream());
    EXPECT_FALSE(media.hasAudioStream());

    const MediaStream &stream = media.streams[0];
    EXPECT_EQ(stream.index, 0u);
    EXPECT_EQ(stream.type, StreamType::Video);
    EXPECT_EQ(stream.status, MetadataStatus::Detected);
    ASSERT_TRUE(stream.codec.has_value());
    EXPECT_EQ(stream.codec->identifier, "mpeg4");
    EXPECT_FALSE(stream.codec->displayName.empty());
    ASSERT_TRUE(stream.duration.has_value());
    EXPECT_EQ(stream.duration->ticks(), 240000);
    ASSERT_TRUE(stream.bitrateBitsPerSecond.has_value());
    EXPECT_GT(*stream.bitrateBitsPerSecond, 0u);
    EXPECT_FALSE(stream.audio.has_value());

    ASSERT_TRUE(stream.video.has_value());
    const VideoStreamMetadata &video = *stream.video;
    ASSERT_TRUE(video.resolution.has_value());
    EXPECT_EQ(video.resolution->width(), 160);
    EXPECT_EQ(video.resolution->height(), 120);
    ASSERT_TRUE(video.nominalFrameRate.has_value());
    ASSERT_TRUE(video.averageFrameRate.has_value());
    EXPECT_TRUE(rationalEquals(video.nominalFrameRate->framesPerSecond(),
                               10, 1));
    EXPECT_TRUE(rationalEquals(video.averageFrameRate->framesPerSecond(),
                               10, 1));
    EXPECT_EQ(video.frameRateMode, core::video::FrameRateMode::Constant);
    ASSERT_TRUE(video.timebase.has_value());
    EXPECT_TRUE(rationalEquals(video.timebase->secondsPerTick(), 1, 10240));
    ASSERT_TRUE(video.pixelFormat.has_value());
    EXPECT_EQ(*video.pixelFormat, "yuv420p");
    ASSERT_TRUE(video.duration.has_value());
    EXPECT_EQ(video.duration->ticks(), 240000);
    ASSERT_TRUE(video.timestampRange.has_value());
    EXPECT_EQ(video.timestampRange->start().ticks(), 0);
    EXPECT_EQ(video.timestampRange->end().ticks(), 240000);
    EXPECT_FALSE(video.scan.has_value());
    EXPECT_FALSE(video.color.hasAny());
    ASSERT_TRUE(video.bitDepth.has_value());
    EXPECT_EQ(*video.bitDepth, 8u);

    ASSERT_TRUE(media.fileIdentity.sizeBytes.has_value());
    EXPECT_EQ(*media.fileIdentity.sizeBytes,
              std::filesystem::file_size(fixture("video_only.mp4")));
    EXPECT_TRUE(media.fileIdentity.canonicalPath.has_value());
}

TEST(FfmpegBackend, ProbesAudioOnlyContainer)
{
    const ProbeResult result = probeFixtureWithService("audio_only.m4a");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    EXPECT_EQ(media.category, MediaCategory::Audio);
    EXPECT_EQ(media.status, MetadataStatus::Detected);
    EXPECT_EQ(media.streamCount(), 1u);
    EXPECT_TRUE(media.hasAudioStream());
    EXPECT_FALSE(media.hasVideoStream());
    ASSERT_TRUE(media.duration.has_value());
    EXPECT_EQ(media.duration->ticks(), 240000);

    const MediaStream &stream = media.streams[0];
    EXPECT_EQ(stream.index, 0u);
    EXPECT_EQ(stream.type, StreamType::Audio);
    ASSERT_TRUE(stream.codec.has_value());
    EXPECT_EQ(stream.codec->identifier, "aac");
    EXPECT_FALSE(stream.video.has_value());

    ASSERT_TRUE(stream.audio.has_value());
    const AudioStreamMetadata &audio = *stream.audio;
    ASSERT_TRUE(audio.sampleRate.has_value());
    EXPECT_EQ(audio.sampleRate->hertz(), 48000);
    ASSERT_TRUE(audio.channelCount.has_value());
    EXPECT_EQ(*audio.channelCount, 2u);
    EXPECT_EQ(audio.channelLayout, ChannelLayout::Stereo);
    ASSERT_TRUE(audio.sampleFormat.has_value());
    EXPECT_EQ(*audio.sampleFormat, "fltp");
    ASSERT_TRUE(audio.timebase.has_value());
    EXPECT_TRUE(rationalEquals(audio.timebase->secondsPerTick(), 1, 48000));
    ASSERT_TRUE(audio.bitrateBitsPerSecond.has_value());
    EXPECT_GT(*audio.bitrateBitsPerSecond, 0u);
    ASSERT_TRUE(audio.duration.has_value());
    EXPECT_EQ(audio.duration->ticks(), 240000);
}

TEST(FfmpegBackend, ProbesAudioVideoContainerWithBothStreamTypes)
{
    const ProbeResult result = probeFixtureWithService("av.mp4");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    EXPECT_EQ(media.category, MediaCategory::Video);
    EXPECT_EQ(media.streamCount(), 2u);
    EXPECT_TRUE(media.hasVideoStream());
    EXPECT_TRUE(media.hasAudioStream());

    const MediaStream &videoStream = media.streams[0];
    const MediaStream &audioStream = media.streams[1];
    EXPECT_EQ(videoStream.index, 0u);
    EXPECT_EQ(videoStream.type, StreamType::Video);
    EXPECT_EQ(audioStream.index, 1u);
    EXPECT_EQ(audioStream.type, StreamType::Audio);
    ASSERT_TRUE(videoStream.video.has_value());
    ASSERT_TRUE(audioStream.audio.has_value());
    EXPECT_EQ(audioStream.audio->channelLayout, ChannelLayout::Stereo);
    ASSERT_TRUE(audioStream.audio->sampleRate.has_value());
    EXPECT_EQ(audioStream.audio->sampleRate->hertz(), 48000);
}

TEST(FfmpegBackend, ProbesMultipleStreamsAndTags)
{
    const ProbeResult result = probeFixtureWithService("multi_stream.mkv");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    ASSERT_TRUE(media.format.has_value());
    EXPECT_EQ(media.format->identifier(), "matroska,webm");
    EXPECT_EQ(media.category, MediaCategory::Video);
    ASSERT_TRUE(media.duration.has_value());
    EXPECT_NEAR(media.duration->ticks(), 245040, 240);
    ASSERT_EQ(media.streamCount(), 4u);

    EXPECT_EQ(media.streams[0].index, 0u);
    EXPECT_EQ(media.streams[0].type, StreamType::Video);
    ASSERT_TRUE(media.streams[0].codec.has_value());
    EXPECT_EQ(media.streams[0].codec->identifier, "mpeg4");

    EXPECT_EQ(media.streams[1].index, 1u);
    EXPECT_EQ(media.streams[1].type, StreamType::Audio);
    ASSERT_TRUE(media.streams[1].codec.has_value());
    EXPECT_EQ(media.streams[1].codec->identifier, "aac");
    ASSERT_TRUE(media.streams[1].language.has_value());
    EXPECT_EQ(*media.streams[1].language, "eng");
    ASSERT_TRUE(media.streams[1].title.has_value());
    EXPECT_EQ(*media.streams[1].title, "English");
    ASSERT_TRUE(media.streams[1].audio.has_value());
    ASSERT_TRUE(media.streams[1].audio->channelCount.has_value());
    EXPECT_EQ(*media.streams[1].audio->channelCount, 1u);
    EXPECT_EQ(media.streams[1].audio->channelLayout, ChannelLayout::Mono);

    EXPECT_EQ(media.streams[2].index, 2u);
    EXPECT_EQ(media.streams[2].type, StreamType::Audio);
    ASSERT_TRUE(media.streams[2].language.has_value());
    EXPECT_EQ(*media.streams[2].language, "fra");
    ASSERT_TRUE(media.streams[2].title.has_value());
    EXPECT_EQ(*media.streams[2].title, "French");

    EXPECT_EQ(media.streams[3].index, 3u);
    EXPECT_EQ(media.streams[3].type, StreamType::Subtitle);
    ASSERT_TRUE(media.streams[3].codec.has_value());
    EXPECT_EQ(media.streams[3].codec->identifier, "subrip");
    ASSERT_TRUE(media.streams[3].language.has_value());
    EXPECT_EQ(*media.streams[3].language, "eng");
    ASSERT_TRUE(media.streams[3].title.has_value());
    EXPECT_EQ(*media.streams[3].title, "Captions");
    EXPECT_FALSE(media.streams[3].video.has_value());
    EXPECT_FALSE(media.streams[3].audio.has_value());
}

TEST(FfmpegBackend, PreservesRichVideoMetadataAndRationals)
{
    const ProbeResult result = probeFixtureWithService("rich_video.mkv");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    ASSERT_EQ(media.streams.size(), 1u);
    const MediaStream &stream = media.streams[0];
    ASSERT_TRUE(stream.codec.has_value());
    EXPECT_EQ(stream.codec->identifier, "ffv1");
    ASSERT_TRUE(stream.video.has_value());
    const VideoStreamMetadata &video = *stream.video;

    ASSERT_TRUE(video.resolution.has_value());
    EXPECT_EQ(video.resolution->width(), 160);
    EXPECT_EQ(video.resolution->height(), 120);
    ASSERT_TRUE(video.nominalFrameRate.has_value());
    EXPECT_TRUE(rationalEquals(video.nominalFrameRate->framesPerSecond(),
                               10, 1));
    ASSERT_TRUE(video.timebase.has_value());
    EXPECT_TRUE(rationalEquals(video.timebase->secondsPerTick(), 1, 1000));
    ASSERT_TRUE(video.pixelAspectRatio.has_value());
    EXPECT_EQ(video.pixelAspectRatio->numerator(), 4);
    EXPECT_EQ(video.pixelAspectRatio->denominator(), 3);
    ASSERT_TRUE(video.scan.has_value());
    EXPECT_TRUE(video.scan->isProgressive());
    ASSERT_TRUE(video.pixelFormat.has_value());
    EXPECT_EQ(*video.pixelFormat, "yuv420p");
    ASSERT_TRUE(video.color.range.has_value());
    EXPECT_EQ(*video.color.range, ColorRange::Limited);
    ASSERT_TRUE(video.color.matrix.has_value());
    EXPECT_EQ(*video.color.matrix, MatrixCoefficients::Bt709);
    ASSERT_TRUE(video.color.colorimetry.has_value());
    EXPECT_EQ(*video.color.colorimetry, core::video::Colorimetry::Bt709);
}

TEST(FfmpegBackend, ReportsMissingDurationAndVariableFrameRateForRawVideo)
{
    const ProbeResult result = probeFixtureWithService("raw_video.m4v");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    EXPECT_EQ(media.category, MediaCategory::Video);
    ASSERT_TRUE(media.format.has_value());
    EXPECT_EQ(media.format->identifier(), "m4v");
    EXPECT_FALSE(media.duration.has_value());

    ASSERT_EQ(media.streams.size(), 1u);
    const MediaStream &stream = media.streams[0];
    EXPECT_FALSE(stream.duration.has_value());
    ASSERT_TRUE(stream.video.has_value());
    const VideoStreamMetadata &video = *stream.video;
    ASSERT_TRUE(video.nominalFrameRate.has_value());
    ASSERT_TRUE(video.averageFrameRate.has_value());
    EXPECT_TRUE(rationalEquals(video.nominalFrameRate->framesPerSecond(),
                               10, 1));
    EXPECT_TRUE(rationalEquals(video.averageFrameRate->framesPerSecond(),
                               25, 1));
    EXPECT_EQ(video.frameRateMode, core::video::FrameRateMode::Variable);
    ASSERT_TRUE(video.timebase.has_value());
    EXPECT_TRUE(rationalEquals(video.timebase->secondsPerTick(), 1, 1200000));
    EXPECT_FALSE(video.duration.has_value());
    EXPECT_FALSE(video.timestampRange.has_value());
    EXPECT_FALSE(video.scan.has_value());
    EXPECT_FALSE(video.color.hasAny());
    ASSERT_TRUE(video.bitDepth.has_value());
    EXPECT_EQ(*video.bitDepth, 8u);
}

TEST(FfmpegBackend, ClassifiesStillImageWithImageMetadata)
{
    const ProbeResult result = probeFixtureWithService("still.bmp");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    EXPECT_EQ(media.category, MediaCategory::Image);
    ASSERT_TRUE(media.format.has_value());
    EXPECT_EQ(media.format->identifier(), "bmp_pipe");
    EXPECT_FALSE(media.duration.has_value());

    ASSERT_TRUE(media.image.has_value());
    const ImageMetadata &image = *media.image;
    ASSERT_TRUE(image.resolution.has_value());
    EXPECT_EQ(image.resolution->width(), 64);
    EXPECT_EQ(image.resolution->height(), 48);
    EXPECT_EQ(image.alpha, ImageAlpha::None);
    EXPECT_FALSE(image.animation.duration.has_value());
    EXPECT_FALSE(image.animation.frameCount.has_value());

    ASSERT_EQ(media.streams.size(), 1u);
    EXPECT_EQ(media.streams[0].type, StreamType::Video);
    ASSERT_TRUE(media.streams[0].codec.has_value());
    EXPECT_EQ(media.streams[0].codec->identifier, "bmp");
}

TEST(FfmpegBackend, DoesNotTrustFileExtensionForContainerDetection)
{
    const ProbeResult result = probeFixtureWithService("video_misnamed.dat");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    EXPECT_EQ(media.category, MediaCategory::Video);
    EXPECT_FALSE(media.image.has_value());
    ASSERT_TRUE(media.format.has_value());
    EXPECT_EQ(media.format->identifier(), "mov,mp4,m4a,3gp,3g2,mj2");
    ASSERT_TRUE(media.format->fileExtension().has_value());
    EXPECT_EQ(*media.format->fileExtension(), "dat");
    ASSERT_TRUE(media.hasVideoStream());
    ASSERT_TRUE(media.streams[0].codec.has_value());
    EXPECT_EQ(media.streams[0].codec->identifier, "mpeg4");
}

TEST(FfmpegBackend, ConvertsLateStartTimestampsToExactRanges)
{
    const ProbeResult result = probeFixtureWithService("late_start.mp4");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    const ProbedMedia &media = *result.media;

    ASSERT_TRUE(media.duration.has_value());
    EXPECT_EQ(media.duration->ticks(), 240000);
    ASSERT_EQ(media.streams.size(), 1u);
    const MediaStream &stream = media.streams[0];
    ASSERT_TRUE(stream.duration.has_value());
    EXPECT_EQ(stream.duration->ticks(), 240000);
    ASSERT_TRUE(stream.video.has_value());
    ASSERT_TRUE(stream.video->timestampRange.has_value());
    const core::types::TimeRange &range = *stream.video->timestampRange;
    EXPECT_EQ(range.start().ticks(), 5 * 240000);
    EXPECT_EQ(range.end().ticks(), 6 * 240000);
    EXPECT_EQ(range.duration().ticks(), 240000);
}

TEST(FfmpegBackend, MapsSurroundChannelLayout)
{
    const ProbeResult result = probeFixtureWithService("surround_51.m4a");

    ASSERT_TRUE(result.succeeded());
    ASSERT_TRUE(result.media.has_value());
    ASSERT_EQ(result.media->streams.size(), 1u);
    ASSERT_TRUE(result.media->streams[0].audio.has_value());
    const AudioStreamMetadata &audio = *result.media->streams[0].audio;

    ASSERT_TRUE(audio.channelCount.has_value());
    EXPECT_EQ(*audio.channelCount, 6u);
    EXPECT_EQ(audio.channelLayout, ChannelLayout::Layout5_1);
    ASSERT_TRUE(audio.sampleRate.has_value());
    EXPECT_EQ(audio.sampleRate->hertz(), 48000);
    ASSERT_TRUE(audio.sampleFormat.has_value());
    EXPECT_EQ(*audio.sampleFormat, "fltp");
}

TEST(FfmpegBackend, RejectsInvalidEmptyCorruptAndTruncatedFixtures)
{
    struct Case
    {
        const char *name;
        std::initializer_list<ProbeFailureKind> allowed;
    };

    const Case cases[] = {
        {"empty.bin", {ProbeFailureKind::CorruptMedia,
                       ProbeFailureKind::UnsupportedFormat}},
        {"invalid.bin", {ProbeFailureKind::CorruptMedia,
                         ProbeFailureKind::UnsupportedFormat}},
        {"corrupt.mp4", {ProbeFailureKind::CorruptMedia,
                         ProbeFailureKind::TruncatedMedia}},
        {"truncated.mp4", {ProbeFailureKind::TruncatedMedia,
                           ProbeFailureKind::CorruptMedia}},
    };

    for (const Case &testCase : cases)
    {
        const ProbeResult result = probeFixtureWithService(testCase.name);
        SCOPED_TRACE(testCase.name);

        ASSERT_FALSE(result.succeeded());
        ASSERT_FALSE(result.media.has_value());
        ASSERT_TRUE(result.failure.has_value());
        const ProbeFailure &failure = *result.failure;
        EXPECT_TRUE(failure.isValid());
        EXPECT_TRUE(failureKindIsOneOf(failure.kind, testCase.allowed));
        EXPECT_EQ(failure.path,
                  fixture(testCase.name));
        ASSERT_TRUE(failure.error.has_value());
        EXPECT_EQ(failure.error->module(), "media");
        EXPECT_TRUE(failure.error->hasDetail());
        EXPECT_FALSE(failure.error->detail().empty());
    }
}

TEST(FfmpegBackend, ValidatesRequestsAndPropagatesFileFailures)
{
    FfmpegBackend backend;
    ProbeCancellationSource cancellation;
    const ProbeCancellationToken token = cancellation.token();

    ProbeBackendRequest request;
    request.path = fixture("video_only.mp4");

    {
        ProbeBackendRequest emptyPath = request;
        emptyPath.path.clear();
        const auto result = backend.probe(emptyPath, token);
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().kind, ProbeFailureKind::InvalidRequest);
    }

    {
        ProbeBackendRequest zeroTimeout = request;
        zeroTimeout.timeout = std::chrono::milliseconds(0);
        const auto result = backend.probe(zeroTimeout, token);
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().kind, ProbeFailureKind::InvalidRequest);
    }

    {
        ProbeBackendRequest zeroStreams = request;
        zeroStreams.maxStreams = 0;
        const auto result = backend.probe(zeroStreams, token);
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().kind, ProbeFailureKind::InvalidRequest);
    }

    {
        ProbeBackendRequest directory = request;
        directory.path = fixture("");
        const auto result = backend.probe(directory, token);
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().kind, ProbeFailureKind::InvalidRequest);
    }

    {
        ProbeBackendRequest missing = request;
        missing.path = fixture("does-not-exist.mp4");
        const auto result = backend.probe(missing, token);
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().kind, ProbeFailureKind::FileNotFound);
    }

    // The service enforces the stream limit across the native response too.
    ProbeOptions options;
    options.useCache = false;
    options.maxStreams = 2;
    const ProbeResult limited =
        probeFixtureWithService("multi_stream.mkv", options);
    ASSERT_FALSE(limited.succeeded());
    ASSERT_TRUE(limited.failure.has_value());
    EXPECT_EQ(limited.failure->kind, ProbeFailureKind::ResourceExhausted);
}

TEST(FfmpegBackend, HonorsPreCancelledToken)
{
    FfmpegBackend backend;
    ProbeCancellationSource cancellation;
    cancellation.cancel();

    ProbeBackendRequest request;
    request.path = fixture("video_only.mp4");
    request.timeout = std::chrono::milliseconds(2500);

    const auto result = backend.probe(request, cancellation.token());

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().kind, ProbeFailureKind::Cancelled);
    EXPECT_TRUE(result.error().isValid());
    ASSERT_TRUE(result.error().error.has_value());
    EXPECT_TRUE(result.error().error->isCancelled());
    EXPECT_TRUE(result.error().error->hasDetail());
}

TEST(FfmpegBackend, RepeatedOpenCloseIsStableWithoutCache)
{
    auto backend = std::make_unique<FfmpegBackend>();
    ProbeServiceConfig config;
    config.workerThreads = 2;
    config.cacheEnabled = false;
    ProbeService service(std::move(backend), config);

    ProbeOptions options;
    options.useCache = false;

    for (int iteration = 0; iteration < 24; ++iteration)
    {
        const ProbeResult video =
            service.probeOne(fixture("video_only.mp4"), options);
        ASSERT_TRUE(video.succeeded()) << "iteration " << iteration;
        ASSERT_TRUE(video.media.has_value());
        EXPECT_EQ(video.media->category, MediaCategory::Video);
        ASSERT_TRUE(video.media->duration.has_value());
        EXPECT_EQ(video.media->duration->ticks(), 240000);

        const ProbeResult audioVideo =
            service.probeOne(fixture("av.mp4"), options);
        ASSERT_TRUE(audioVideo.succeeded()) << "iteration " << iteration;
        ASSERT_TRUE(audioVideo.media.has_value());
        EXPECT_EQ(audioVideo.media->streamCount(), 2u);

        const ProbeResult invalid =
            service.probeOne(fixture("corrupt.mp4"), options);
        ASSERT_FALSE(invalid.succeeded()) << "iteration " << iteration;
        ASSERT_TRUE(invalid.failure.has_value());
    }
}

TEST(FfmpegBackend, ConcurrentAsyncProbesUseIndependentContexts)
{
    auto backend = std::make_unique<FfmpegBackend>();
    ProbeServiceConfig config;
    config.workerThreads = 2;
    config.cacheEnabled = false;
    ProbeService service(std::move(backend), config);

    ProbeOptions options;
    options.useCache = false;

    std::vector<std::filesystem::path> firstPaths;
    std::vector<std::filesystem::path> secondPaths;

    for (int index = 0; index < 8; ++index)
    {
        firstPaths.push_back(fixture("av.mp4"));
        secondPaths.push_back(fixture("audio_only.m4a"));
        firstPaths.push_back(fixture("video_only.mp4"));
        secondPaths.push_back(fixture("multi_stream.mkv"));
    }

    const auto firstTask = service.probeAsync(firstPaths, options);
    const auto secondTask = service.probeAsync(secondPaths, options);
    ASSERT_TRUE(firstTask);
    ASSERT_TRUE(secondTask);

    const ProbeBatchResult first = firstTask.value()->wait();
    const ProbeBatchResult second = secondTask.value()->wait();

    ASSERT_TRUE(first.succeeded());
    ASSERT_TRUE(second.succeeded());

    for (std::size_t index = 0; index < first.results.size(); ++index)
    {
        const ProbeResult &result = first.results[index];
        ASSERT_TRUE(result.succeeded());
        ASSERT_TRUE(result.media.has_value());
        EXPECT_TRUE(result.media->hasVideoStream());
        // Even entries are av.mp4 (audio + video); odd entries are video_only.mp4.
        EXPECT_EQ(result.media->hasAudioStream(), index % 2 == 0);
    }

    for (std::size_t index = 0; index < second.results.size(); ++index)
    {
        const ProbeResult &result = second.results[index];
        ASSERT_TRUE(result.succeeded());
        ASSERT_TRUE(result.media.has_value());
        EXPECT_EQ(result.media->streamCount(),
                  index % 2 == 0 ? 1u : 4u);
    }
}
#endif // KEYMIST_HAS_FFMPEG

#ifdef KEYMIST_HAS_FFMPEG
TEST(FfmpegRuntimeDisabled, IsNotApplicableWhenEnabled)
{
    SUCCEED();
}
#else
TEST(FfmpegRuntimeDisabled, ReportsDisabledRuntimeAndBackend)
{
    const RuntimeInfo info = ffmpeg::runtimeInfo();
    EXPECT_FALSE(info.compiledIn);
    EXPECT_FALSE(info.available);
    EXPECT_EQ(info.availability, Availability::Disabled);
    EXPECT_FALSE(info.loggingInitialized);
    EXPECT_TRUE(info.libraries.empty());
    EXPECT_FALSE(info.status.empty());
    EXPECT_FALSE(ffmpeg::ensureRuntimeInitialized());

    EXPECT_EQ(ffmpeg::classifyError(0), ErrorCategory::None);
    EXPECT_EQ(ffmpeg::classifyError(-2), ErrorCategory::MissingFfmpeg);
    EXPECT_NE(ffmpeg::describeError(-2).find("not compiled"),
              std::string::npos);

    FfmpegBackend backend;
    EXPECT_EQ(backend.identifier(), "ffmpeg");
    EXPECT_EQ(backend.version(), "unavailable");

    ProbeBackendRequest request;
    request.path = "sample.mp4";
    ProbeCancellationSource cancellation;
    const auto result = backend.probe(request, cancellation.token());
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().kind, ProbeFailureKind::BackendUnavailable);
    EXPECT_TRUE(result.error().isValid());
}
#endif

} // namespace
} // namespace keymist::media::probe
