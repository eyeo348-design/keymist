#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/time/FrameRate.h"
#include "keymist/core/time/SampleRate.h"
#include "keymist/core/time/Timebase.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/video/AspectRatio.h"
#include "keymist/core/video/ScanMode.h"
#include "keymist/core/video/VideoResolution.h"
#include "keymist/media/AudioStreamMetadata.h"
#include "keymist/media/ImageMetadata.h"
#include "keymist/media/MediaFormat.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/MediaSource.h"
#include "keymist/media/MediaStream.h"
#include "keymist/media/VideoStreamMetadata.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::time::FrameRate;
using keymist::core::time::SampleRate;
using keymist::core::time::Timebase;
using keymist::core::types::MediaSourceId;
using keymist::core::types::TimeValue;
using keymist::core::video::FrameRateMode;
using keymist::core::video::PixelAspectRatio;
using keymist::core::video::VideoResolution;
using keymist::core::video::VideoScan;
using keymist::media::AnimationStatus;
using keymist::media::AudioStreamMetadata;
using keymist::media::ChannelLayout;
using keymist::media::CodecInfo;
using keymist::media::ImageAlpha;
using keymist::media::ImageMetadata;
using keymist::media::ImageOrientation;
using keymist::media::MediaAvailability;
using keymist::media::MediaFileIdentity;
using keymist::media::MediaFormat;
using keymist::media::MediaLocation;
using keymist::media::MediaSource;
using keymist::media::MediaSourceInfo;
using keymist::media::MediaSourceUpdate;
using keymist::media::MediaSourceType;
using keymist::media::MediaStream;
using keymist::media::MediaCategory;
using keymist::media::MetadataStatus;
using keymist::media::StreamType;
using keymist::media::VideoStreamMetadata;

MediaSourceId makeId()
{
    const auto id = MediaSourceId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(MediaSourceId{});
}

MediaLocation makeLocation(std::string path = "C:/media/a.mp4",
                           MediaAvailability availability =
                               MediaAvailability::Available)
{
    const auto location = MediaLocation::create(
        std::filesystem::path(path), std::filesystem::path(path),
        availability);
    EXPECT_TRUE(location);
    return location.valueOr(MediaLocation{});
}

MediaSourceInfo makeInfo(MediaCategory category = MediaCategory::Video,
                         MediaAvailability availability =
                             MediaAvailability::Available)
{
    MediaSourceInfo info;
    info.originalFileName = "sample.mp4";
    info.sourceType = MediaSourceType::LocalFile;
    info.category = category;
    info.location = makeLocation("C:/media/sample.mp4", availability);
    info.status = MetadataStatus::Detected;
    return info;
}

MediaSource makeSource(const MediaSourceInfo &info,
                       MediaSourceId id = MediaSourceId{})
{
    const auto source = id.isValid() ? MediaSource::create(id, info)
                                     : MediaSource::create(info);
    EXPECT_TRUE(source);
    return source.valueOr(MediaSource{});
}

TEST(MediaLocation, RejectsInvalidPathsAndAvailability)
{
    EXPECT_FALSE(MediaLocation::create({}, "b.mp4").hasValue());
    EXPECT_FALSE(MediaLocation::create("a.mp4", {}).hasValue());
    EXPECT_FALSE(MediaLocation::create("a.mp4", "a.mp4",
                                       static_cast<MediaAvailability>(99))
                     .hasValue());
}

TEST(MediaLocation, RelinkKeepsOriginalAndMarksUnverified)
{
    const auto location = makeLocation("C:/media/a.mp4");

    const auto relinked = location.relinked("D:/media/b.mp4");
    ASSERT_TRUE(relinked);
    EXPECT_EQ(relinked.value().originalPath(),
              std::filesystem::path("C:/media/a.mp4"));
    EXPECT_EQ(relinked.value().currentPath(),
              std::filesystem::path("D:/media/b.mp4"));
    EXPECT_EQ(relinked.value().availability(),
              MediaAvailability::Unverified);
    EXPECT_FALSE(relinked.value().isAvailable());
    EXPECT_FALSE(relinked.value().requiresAttention());

    const auto missing =
        location.withAvailability(MediaAvailability::Missing);
    ASSERT_TRUE(missing);
    EXPECT_TRUE(missing.value().isMissing());
    EXPECT_TRUE(missing.value().requiresAttention());
    EXPECT_FALSE(relinked.hasValue() && relinked.value().isMissing());
}

TEST(MediaFileIdentity, EmptyIdentityIsValidButCarriesNothing)
{
    const MediaFileIdentity identity;
    EXPECT_FALSE(identity.hasAny());
    EXPECT_TRUE(identity.isValid());
}

TEST(MediaFormat, RejectsIncompleteIdentity)
{
    EXPECT_FALSE(MediaFormat::create("", "MPEG-4").hasValue());
    EXPECT_FALSE(MediaFormat::create("mp4", "").hasValue());

    const auto format = MediaFormat::create("mp4", "MPEG-4", "video/mp4",
                                            ".mp4");
    ASSERT_TRUE(format);
    EXPECT_TRUE(format.value().isValid());
    EXPECT_TRUE(format.value().hasMimeType());
    EXPECT_TRUE(format.value().hasFileExtension());

    const auto codec = CodecInfo::create("h264", "H.264 / AVC");
    ASSERT_TRUE(codec);
    EXPECT_TRUE(codec.value().isValid());
    EXPECT_FALSE(CodecInfo::create("", "H.264").hasValue());
}

TEST(MediaSource, RequiresStableIdentityAndValidLocation)
{
    EXPECT_FALSE(MediaSource::create(MediaSourceId{}, makeInfo()).hasValue());
    ASSERT_TRUE(MediaSourceId::generate());

    auto info = makeInfo();
    info.originalFileName.clear();
    EXPECT_FALSE(MediaSource::create(makeId(), info).hasValue());

    auto badLocation = makeInfo();
    badLocation.location = MediaLocation{};
    EXPECT_FALSE(MediaSource::create(makeId(), badLocation).hasValue());
}

TEST(MediaSource, SupportsMultipleStreamsOfTheSameType)
{
    auto info = makeInfo();
    info.duration = TimeValue::fromTicks(240000);

    MediaStream video;
    video.index = 0;
    video.type = StreamType::Video;
    video.codec = CodecInfo::create("h264", "H.264 / AVC").value();

    MediaStream english;
    english.index = 1;
    english.type = StreamType::Audio;
    english.language = "en";

    MediaStream french;
    french.index = 2;
    french.type = StreamType::Audio;
    french.language = "fr";

    info.streams = {video, english, french};

    const auto source = makeSource(info);
    ASSERT_TRUE(source.isValid());
    EXPECT_EQ(source.streamCount(), 3U);
    EXPECT_EQ(source.streamCount(StreamType::Audio), 2U);
    EXPECT_TRUE(source.hasVideoStream());
    EXPECT_TRUE(source.hasAudioStream());
    EXPECT_NE(source.findStream(1), nullptr);
    EXPECT_EQ(source.findStream(1)->language, std::optional<std::string>("en"));
    EXPECT_EQ(source.findStream(9), nullptr);
}

TEST(MediaSource, RejectsDuplicateStreamIndexes)
{
    auto info = makeInfo();
    info.streams.resize(2);
    info.streams[0].index = 0;
    info.streams[0].type = StreamType::Video;
    info.streams[1].index = 0;
    info.streams[1].type = StreamType::Audio;

    const auto source = MediaSource::create(makeId(), info);
    ASSERT_TRUE(source.hasError());
    EXPECT_EQ(source.error().code(), ErrorCode::InvalidMediaMetadata);
}

TEST(MediaSource, RejectsStreamMetadataOfTheWrongType)
{
    auto info = makeInfo();
    MediaStream stream;
    stream.index = 0;
    stream.type = StreamType::Video;
    stream.audio = AudioStreamMetadata{};
    info.streams = {stream};

    EXPECT_FALSE(MediaSource::create(makeId(), info).hasValue());
}

TEST(MediaSource, DescribesConstantAndVariableFrameRate)
{
    auto constantInfo = makeInfo();
    MediaStream cfr;
    cfr.index = 0;
    cfr.type = StreamType::Video;
    cfr.video = VideoStreamMetadata{};
    cfr.video->resolution = VideoResolution::fhd1080p();
    cfr.video->nominalFrameRate = FrameRate::film24();
    cfr.video->averageFrameRate = FrameRate::film24();
    cfr.video->frameRateMode = FrameRateMode::Constant;
    cfr.video->scan = VideoScan::progressive();
    cfr.video->pixelAspectRatio = PixelAspectRatio::squarePixels();
    cfr.video->bitDepth = 10;
    cfr.video->pixelFormat = "yuv420p10le";
    constantInfo.streams = {cfr};

    const auto constant = makeSource(constantInfo);
    ASSERT_TRUE(constant.isValid());
    ASSERT_NE(constant.findStream(0), nullptr);
    EXPECT_EQ(constant.findStream(0)->video->frameRateMode,
              FrameRateMode::Constant);

    auto variableInfo = makeInfo();
    MediaStream vfr;
    vfr.index = 0;
    vfr.type = StreamType::Video;
    vfr.video = VideoStreamMetadata{};
    vfr.video->nominalFrameRate = FrameRate::rate30();
    vfr.video->averageFrameRate = FrameRate::ntsc29_97();
    vfr.video->frameRateMode = FrameRateMode::Variable;
    vfr.video->timebase = Timebase::milliseconds();
    vfr.video->timestampRange =
        keymist::core::types::TimeRange::fromBounds(TimeValue::fromTicks(0),
                                                    TimeValue::fromTicks(240000))
            .value();
    variableInfo.streams = {vfr};

    const auto variable = makeSource(variableInfo);
    ASSERT_TRUE(variable.isValid());
    EXPECT_EQ(variable.findStream(0)->video->frameRateMode,
              FrameRateMode::Variable);
}

TEST(MediaSource, AudioLayoutMustMatchChannelCount)
{
    auto info = makeInfo(MediaCategory::Audio);
    MediaStream audio;
    audio.index = 0;
    audio.type = StreamType::Audio;
    audio.audio = AudioStreamMetadata{};
    audio.audio->sampleRate = SampleRate::hz48000();
    audio.audio->channelCount = 6;
    audio.audio->channelLayout = ChannelLayout::Layout5_1;
    audio.audio->sampleFormat = "f32";
    info.streams = {audio};

    EXPECT_TRUE(makeSource(info).isValid());

    info.streams[0].audio->channelCount = 2;
    EXPECT_FALSE(MediaSource::create(makeId(), info).hasValue());
}

TEST(MediaSource, ImageMetadataRepresentsAnimation)
{
    auto info = makeInfo(MediaCategory::Image);
    info.image = ImageMetadata{};
    info.image->resolution = VideoResolution::square1080();
    info.image->alpha = ImageAlpha::Present;
    info.image->orientation = ImageOrientation::Normal;
    info.image->animation.status = AnimationStatus::Animated;
    info.image->animation.frameCount = 12;
    info.image->animation.duration = TimeValue::fromTicks(120000);
    info.image->animation.loops = true;

    const auto source = makeSource(info);
    ASSERT_TRUE(source.isValid());
    ASSERT_TRUE(source.image().has_value());
    EXPECT_TRUE(source.image()->animation.isValid());
    EXPECT_EQ(source.image()->animation.frameCount, 12U);
}

TEST(MediaSource, UnknownMetadataStaysUnknown)
{
    const auto source = makeSource(makeInfo());
    EXPECT_FALSE(source.format().has_value());
    EXPECT_FALSE(source.duration().has_value());
    EXPECT_FALSE(source.image().has_value());
    EXPECT_TRUE(source.streams().empty());
}

TEST(MediaSource, PartialUpdatePreservesUntouchedFields)
{
    auto info = makeInfo();
    info.duration = TimeValue::fromTicks(240000);
    info.status = MetadataStatus::Partial;
    info.format = MediaFormat::create("mp4", "MPEG-4").value();

    const auto source = makeSource(info);

    MediaSourceUpdate update;
    update.status = MetadataStatus::Detected;
    update.category = MediaCategory::Audio;

    const auto updated = source.withUpdate(update);
    ASSERT_TRUE(updated);
    EXPECT_EQ(updated.value().id(), source.id());
    EXPECT_EQ(updated.value().category(), MediaCategory::Audio);
    EXPECT_EQ(updated.value().status(), MetadataStatus::Detected);
    EXPECT_EQ(updated.value().duration(), info.duration);
    EXPECT_EQ(updated.value().format(), info.format);
    EXPECT_EQ(updated.value().originalFileName(), info.originalFileName);
}

TEST(MediaSource, IdentitySurvivesRelinkAndAvailabilityChanges)
{
    const auto id = makeId();
    const auto source = makeSource(makeInfo(), id);

    const auto missing =
        source.withAvailability(MediaAvailability::Missing);
    ASSERT_TRUE(missing);
    EXPECT_EQ(missing.value().id(), id);
    EXPECT_FALSE(missing.value().location().isAvailable());

    const auto relinked = missing.value().relinked("D:/media/b.mp4");
    ASSERT_TRUE(relinked);
    EXPECT_EQ(relinked.value().id(), id);
    EXPECT_EQ(relinked.value().location().originalPath(),
              std::filesystem::path("C:/media/sample.mp4"));
    EXPECT_EQ(relinked.value().location().currentPath(),
              std::filesystem::path("D:/media/b.mp4"));
    EXPECT_EQ(relinked.value().location().availability(),
              MediaAvailability::Unverified);
}

TEST(MediaSource, RejectsNegativeDurationAndInvalidStatus)
{
    auto negative = makeInfo();
    negative.duration = TimeValue::fromTicks(-1);
    EXPECT_FALSE(MediaSource::create(makeId(), negative).hasValue());

    auto badStatus = makeInfo();
    badStatus.status = static_cast<MetadataStatus>(99);
    EXPECT_FALSE(MediaSource::create(makeId(), badStatus).hasValue());
}

} // namespace
