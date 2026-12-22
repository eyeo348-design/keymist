#pragma once

#include "keymist/core/types/Ids.h"
#include "keymist/core/types/Rational.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/types/Version.h"
#include "keymist/core/uuid/Uuid.h"
#include "keymist/core/video/ScanMode.h"
#include "keymist/core/video/SequenceConfig.h"
#include "keymist/core/video/VideoFormat.h"
#include "keymist/media/AudioStreamMetadata.h"
#include "keymist/media/ColorMetadata.h"
#include "keymist/media/ImageMetadata.h"
#include "keymist/media/MediaCatalog.h"
#include "keymist/media/MediaFormat.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/MediaSource.h"
#include "keymist/media/MediaStream.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/media/VideoStreamMetadata.h"
#include "keymist/project/Clip.h"
#include "keymist/project/Marker.h"
#include "keymist/project/MediaAsset.h"
#include "keymist/project/MediaBin.h"
#include "keymist/project/MediaLibrary.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectMetadata.h"
#include "keymist/project/ProjectSettings.h"
#include "keymist/project/ProjectTypes.h"
#include "keymist/project/Sequence.h"
#include "keymist/project/Track.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keymist::project_io::test_support
{

using namespace keymist::project;

// Converts a UTF-8 literal to std::string without depending on the source or
// execution character set. All test literals below are ASCII escapes, so this
// file stays portable between MSVC and GCC builds.
inline std::string utf8(const char8_t *text)
{
    return std::string(reinterpret_cast<const char *>(text));
}

// Fixed UUIDs keep the suite deterministic and let tests assert that identities
// survive a save/load cycle unchanged.
inline core::uuid::Uuid uuid(std::string_view text)
{
    const auto parsed = core::uuid::Uuid::parse(text);
    EXPECT_TRUE(parsed);
    return parsed.valueOr(core::uuid::Uuid{});
}

template <typename Id> Id id(std::string_view text)
{
    const auto value = Id::fromUuid(uuid(text));
    EXPECT_TRUE(value);
    return value.valueOr(Id{});
}

inline core::types::Rational rational(std::int32_t numerator,
                                      std::int32_t denominator)
{
    const auto value =
        core::types::Rational::fromFraction(numerator, denominator);
    EXPECT_TRUE(value);
    return value.valueOr(core::types::Rational{});
}

inline project::WallClockTime wallClock(std::int64_t seconds,
                                        std::int64_t nanoseconds = 0)
{
    const auto elapsed = std::chrono::seconds(seconds) +
                         std::chrono::nanoseconds(nanoseconds);

    return project::WallClockTime(
        std::chrono::duration_cast<std::chrono::system_clock::duration>(
            elapsed));
}

inline core::video::VideoResolution resolution(std::int64_t width,
                                               std::int64_t height)
{
    const auto value =
        core::video::VideoResolution::fromDimensions(width, height);
    EXPECT_TRUE(value);
    return value.valueOr(core::video::VideoResolution{});
}

inline core::video::SequenceConfig makeConfig(
    std::int64_t width, std::int64_t height, std::int32_t fpsNumerator,
    std::int32_t fpsDenominator, core::video::VideoScan scan,
    std::int32_t aspectNumerator = 1, std::int32_t aspectDenominator = 1,
    core::video::Colorimetry colorimetry = core::video::Colorimetry::Bt709)
{
    const auto frameRate = core::time::FrameRate::fromFraction(fpsNumerator,
                                                               fpsDenominator);
    EXPECT_TRUE(frameRate);

    const auto pixelAspect = core::video::PixelAspectRatio::fromFraction(
        aspectNumerator, aspectDenominator);
    EXPECT_TRUE(pixelAspect);

    const auto format = core::video::VideoFormat::create(
        resolution(width, height), frameRate.valueOr(core::time::FrameRate{}),
        scan, pixelAspect.valueOr(core::video::PixelAspectRatio{}),
        colorimetry);
    EXPECT_TRUE(format);

    const auto config = core::video::SequenceConfig::create(
        format.valueOr(core::video::VideoFormat{}));
    EXPECT_TRUE(config);
    return config.valueOr(core::video::SequenceConfig{});
}

inline keymist::media::MediaLocation makeLocation(
    std::filesystem::path originalPath, std::filesystem::path currentPath,
    keymist::media::MediaAvailability availability)
{
    const auto location = keymist::media::MediaLocation::create(
        std::move(originalPath), std::move(currentPath), availability);
    EXPECT_TRUE(location);
    return location.valueOr(keymist::media::MediaLocation{});
}

inline keymist::media::MediaStream makeVideoStream()
{
    keymist::media::MediaStream stream;
    stream.index = 0;
    stream.type = keymist::media::StreamType::Video;
    stream.status = keymist::media::MetadataStatus::Detected;

    const auto codec = keymist::media::CodecInfo::create("h264", "H.264");
    EXPECT_TRUE(codec);
    stream.codec = codec.valueOr(keymist::media::CodecInfo{});
    stream.language = "und";
    stream.title = "Main video";
    stream.duration = core::types::TimeValue::fromTicks(240000 * 20);
    stream.bitrateBitsPerSecond = 5000000;

    keymist::media::VideoStreamMetadata video;
    video.resolution = resolution(1920, 1080);
    video.nominalFrameRate =
        core::time::FrameRate::fromFraction(30000, 1001).valueOr(
            core::time::FrameRate{});
    video.averageFrameRate =
        core::time::FrameRate::fromFraction(60000, 1001).valueOr(
            core::time::FrameRate{});
    video.frameRateMode = core::video::FrameRateMode::Variable;
    video.timebase = core::time::Timebase::fromSecondsPerTick(rational(1001, 30000))
                         .valueOr(core::time::Timebase{});
    video.scan = core::video::VideoScan::interlaced(
                     core::video::FieldOrder::TopFieldFirst)
                     .valueOr(core::video::VideoScan{});
    video.pixelAspectRatio = core::video::PixelAspectRatio::fromFraction(4, 3)
                                 .valueOr(core::video::PixelAspectRatio{});
    video.color.colorimetry = core::video::Colorimetry::Bt2020;
    video.color.matrix = keymist::media::MatrixCoefficients::Bt2020NonConstant;
    video.color.range = keymist::media::ColorRange::Full;
    video.bitDepth = 10;
    video.pixelFormat = "yuv420p10le";
    video.bitrateBitsPerSecond = 5000000;
    video.duration = core::types::TimeValue::fromTicks(240000 * 20);
    video.timestampRange = core::types::TimeRange::fromBounds(
                               core::types::TimeValue::fromTicks(-1000),
                               core::types::TimeValue::fromTicks(240000 * 20))
                               .valueOr(core::types::TimeRange{});
    stream.video = video;
    return stream;
}

inline keymist::media::MediaStream makeAudioStream()
{
    keymist::media::MediaStream stream;
    stream.index = 1;
    stream.type = keymist::media::StreamType::Audio;
    stream.status = keymist::media::MetadataStatus::Partial;

    const auto codec = keymist::media::CodecInfo::create("aac", "AAC");
    EXPECT_TRUE(codec);
    stream.codec = codec.valueOr(keymist::media::CodecInfo{});
    stream.language = "jpn";
    stream.title = "Main audio";
    stream.duration = core::types::TimeValue::fromTicks(240000 * 20);
    stream.bitrateBitsPerSecond = 128000;

    keymist::media::AudioStreamMetadata audio;
    audio.sampleRate =
        core::time::SampleRate::fromHertz(48000).valueOr(core::time::SampleRate{});
    audio.channelCount = 6;
    audio.channelLayout = keymist::media::ChannelLayout::Layout5_1;
    audio.bitDepth = 24;
    audio.sampleFormat = "fltp";
    audio.bitrateBitsPerSecond = 128000;
    audio.duration = core::types::TimeValue::fromTicks(240000 * 20);
    audio.timebase = core::time::Timebase::fromSecondsPerTick(
                         rational(1, 48000))
                         .valueOr(core::time::Timebase{});
    audio.sampleCount = 48000LL * 20;
    stream.audio = audio;
    return stream;
}

inline keymist::media::MediaSource makeRichSource()
{
    const auto sourceId = id<core::types::MediaSourceId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000001");

    keymist::media::MediaSourceInfo info;
    info.originalFileName = "clip one.mp4";
    info.sourceType = keymist::media::MediaSourceType::LocalFile;
    info.category = keymist::media::MediaCategory::Video;
    info.location = makeLocation(
        std::filesystem::path(u8"assets/\u7d20\u6750/clip one.mp4"),
        std::filesystem::path(u8"D:/Media/\u30af\u30ea\u30c3\u30d7 one.mp4"),
        keymist::media::MediaAvailability::Available);

    info.fileIdentity.sizeBytes = 123456789ULL;
    info.fileIdentity.lastModified = wallClock(1700000000, 123456789);
    info.fileIdentity.canonicalPath =
        utf8(u8"D:\\Media\\\u30af\u30ea\u30c3\u30d7 one.mp4");
    info.fileIdentity.fingerprint = "sha256:0123456789abcdef";

    const auto format = keymist::media::MediaFormat::create(
        "mp4", "MPEG-4", std::string("video/mp4"), std::string("mp4"));
    EXPECT_TRUE(format);
    info.format = format.valueOr(keymist::media::MediaFormat{});
    info.duration = core::types::TimeValue::fromTicks(240000 * 20);
    info.status = keymist::media::MetadataStatus::Detected;

    keymist::media::ImageMetadata image;
    image.resolution = resolution(1920, 1080);
    image.pixelAspectRatio = core::video::PixelAspectRatio::fromFraction(4, 3)
                                 .valueOr(core::video::PixelAspectRatio{});
    image.bitDepth = 10;
    image.color.colorimetry = core::video::Colorimetry::Bt709;
    image.color.matrix = keymist::media::MatrixCoefficients::Bt709;
    image.color.range = keymist::media::ColorRange::Limited;
    image.alpha = keymist::media::ImageAlpha::Present;
    image.orientation = keymist::media::ImageOrientation::Rotate90Clockwise;
    image.animation.status = keymist::media::AnimationStatus::Animated;
    image.animation.frameCount = 42;
    image.animation.duration = core::types::TimeValue::fromTicks(240000);
    image.animation.loops = true;
    info.image = image;

    info.streams.push_back(makeVideoStream());
    info.streams.push_back(makeAudioStream());

    const auto source =
        keymist::media::MediaSource::create(sourceId, std::move(info));
    EXPECT_TRUE(source);
    return source.valueOr(keymist::media::MediaSource{});
}

inline ProjectDocument makeRichProject()
{
    const auto projectId = id<core::types::ProjectId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000010");

    const auto metadata = ProjectMetadata::create(
        utf8(u8"Rich \u30d7\u30ed\u30b8\u30a7\u30af\u30c8"),
        wallClock(1700000000, 123456789), wallClock(1700000100, 987654321),
        core::types::Version{0, 1, 0}, kProjectFormatVersion,
        utf8(u8"\u8aac\u660e text"), utf8(u8"\u4f5c\u8005"));
    EXPECT_TRUE(metadata);

    const auto settings =
        ProjectSettings::create(makeConfig(1280, 720, 25, 1,
                                           core::video::VideoScan::progressive(),
                                           2, 1, core::video::Colorimetry::Bt2020));
    EXPECT_TRUE(settings);

    const auto source = makeRichSource();
    const auto mediaId = id<core::types::MediaId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000020");
    const auto sourceId = source.id();

    const auto rootBinId = id<core::types::MediaBinId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000030");
    const auto footageBinId = id<core::types::MediaBinId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000031");
    const auto unicodeBinId = id<core::types::MediaBinId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000032");

    const auto rootBin = project::MediaBin::create(rootBinId, "Media", std::nullopt);
    const auto footageBin = project::MediaBin::create(
        footageBinId, "Footage", rootBinId);
    const auto unicodeBin = project::MediaBin::create(
        unicodeBinId, utf8(u8"\u65e5\u672c\u8a9e"), footageBinId);
    EXPECT_TRUE(rootBin);
    EXPECT_TRUE(footageBin);
    EXPECT_TRUE(unicodeBin);

    project::MediaAssetInfo assetInfo;
    assetInfo.sourceId = sourceId;
    assetInfo.displayName = utf8(u8"\u30af\u30ea\u30c3\u30d7");
    assetInfo.binId = unicodeBinId;
    assetInfo.importedAt = wallClock(1700000050, 42);
    const auto asset = project::MediaAsset::create(mediaId, assetInfo);
    EXPECT_TRUE(asset);

    std::vector<project::MediaBin> bins;
    bins.push_back(rootBin.valueOr(project::MediaBin{}));
    bins.push_back(footageBin.valueOr(project::MediaBin{}));
    bins.push_back(unicodeBin.valueOr(project::MediaBin{}));

    std::vector<project::MediaAsset> assets;
    assets.push_back(asset.valueOr(project::MediaAsset{}));

    const auto library = project::MediaLibrary::create(
        rootBinId, std::move(bins), std::move(assets));
    EXPECT_TRUE(library);

    keymist::media::MediaCatalog catalog;
    EXPECT_TRUE(catalog.addSource(source));

    const auto sequenceId = id<core::types::SequenceId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000040");
    const auto sequenceConfig = makeConfig(
        1920, 1080, 30000, 1001,
        core::video::VideoScan::interlaced(core::video::FieldOrder::TopFieldFirst)
            .valueOr(core::video::VideoScan{}),
        1, 1, core::video::Colorimetry::Bt709);

    auto sequence = project::Sequence::create(sequenceId, "Main Sequence",
                                               sequenceConfig);
    EXPECT_TRUE(sequence);
    project::Sequence mainSequence = sequence.valueOr(project::Sequence{});

    const auto videoTrackId = id<core::types::TrackId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000050");
    const auto audioTrackId = id<core::types::TrackId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000051");

    auto videoTrack =
        project::Track::create(videoTrackId, "V1", project::TrackType::Video, 0);
    auto audioTrack =
        project::Track::create(audioTrackId, "A1", project::TrackType::Audio, 0);
    EXPECT_TRUE(videoTrack);
    EXPECT_TRUE(audioTrack);

    const auto linkGroup = id<core::types::LinkGroupId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000060");
    const auto videoClipId = id<core::types::ClipId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000070");
    const auto audioClipId = id<core::types::ClipId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000071");

    const auto sourceRange = core::types::TimeRange::fromBounds(
        core::types::TimeValue::fromTicks(24000),
        core::types::TimeValue::fromTicks(24000 + 240000 * 2))
                                 .valueOr(core::types::TimeRange{});

    auto videoClip = project::Clip::create(
        videoClipId, mediaId, project::ClipType::Video,
        core::types::TimeValue::fromTicks(240000 * 5), sourceRange,
        "Linked video", linkGroup);
    auto audioClip = project::Clip::create(
        audioClipId, mediaId, project::ClipType::Audio,
        core::types::TimeValue::fromTicks(240000 * 5), sourceRange,
        "Linked audio", linkGroup);
    EXPECT_TRUE(videoClip);
    EXPECT_TRUE(audioClip);

    const auto clipMarkerId = id<core::types::MarkerId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000080");
    const auto clipMarker = project::Marker::create(
        clipMarkerId, "Clip mark",
        core::types::TimeValue::fromTicks(24000 + 240));
    EXPECT_TRUE(clipMarker);

    auto videoClipWithMarker =
        videoClip.valueOr(project::Clip{}).withAddedMarker(
            clipMarker.valueOr(project::Marker{}));
    EXPECT_TRUE(videoClipWithMarker);

    auto video = videoTrack.valueOr(project::Track{});
    auto audio = audioTrack.valueOr(project::Track{});
    EXPECT_TRUE(video.addClip(videoClipWithMarker.valueOr(project::Clip{})));
    EXPECT_TRUE(audio.addClip(audioClip.valueOr(project::Clip{})));

    const auto sequenceMarkerId = id<core::types::MarkerId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000081");
    const auto sequenceMarker = project::Marker::create(
        sequenceMarkerId, "Sequence mark",
        core::types::TimeValue::fromTicks(240000 * 3));
    EXPECT_TRUE(sequenceMarker);

    EXPECT_TRUE(mainSequence.addTrack(std::move(video)));
    EXPECT_TRUE(mainSequence.addTrack(std::move(audio)));
    EXPECT_TRUE(
        mainSequence.addMarker(sequenceMarker.valueOr(project::Marker{})));
    EXPECT_TRUE(mainSequence.setExplicitEnd(
        core::types::TimeValue::fromTicks(240000 * 30)));

    const auto secondSequenceId = id<core::types::SequenceId>(
        "018f0a1e-7b2c-7a4d-8e9f-000000000041");
    auto secondSequence = project::Sequence::create(
        secondSequenceId, "Second Sequence",
        makeConfig(640, 360, 24, 1, core::video::VideoScan::psf()));
    EXPECT_TRUE(secondSequence);

    std::vector<project::Sequence> sequences;
    sequences.push_back(std::move(mainSequence));
    sequences.push_back(secondSequence.valueOr(project::Sequence{}));

    const auto document = ProjectDocument::create(
        projectId, metadata.valueOr(ProjectMetadata{}),
        settings.valueOr(ProjectSettings{}), std::move(sequences),
        library.valueOr(MediaLibrary{}), std::move(catalog));
    EXPECT_TRUE(document);
    return document.valueOr(ProjectDocument{});
}

} // namespace keymist::project_io::test_support
