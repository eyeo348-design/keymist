#pragma once

#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/types/Version.h"
#include "keymist/media/MediaCatalog.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/MediaSource.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/project/Clip.h"
#include "keymist/project/Marker.h"
#include "keymist/project/MediaAsset.h"
#include "keymist/project/MediaBin.h"
#include "keymist/project/MediaLibrary.h"
#include "keymist/project/ProjectDocument.h"
#include "keymist/project/ProjectMetadata.h"
#include "keymist/project/ProjectSettings.h"
#include "keymist/project/Sequence.h"
#include "keymist/project/Track.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace keymist::project::test_support
{

inline WallClockTime wallClock(std::int64_t seconds = 0)
{
    return WallClockTime(std::chrono::seconds(seconds));
}

inline core::types::ProjectId makeProjectId()
{
    const auto id = core::types::ProjectId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(core::types::ProjectId{});
}

inline core::types::MediaId makeMediaId()
{
    const auto id = core::types::MediaId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(core::types::MediaId{});
}

inline core::types::MediaSourceId makeMediaSourceId()
{
    const auto id = core::types::MediaSourceId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(core::types::MediaSourceId{});
}

inline core::types::MediaBinId makeBinId()
{
    const auto id = core::types::MediaBinId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(core::types::MediaBinId{});
}

inline core::types::MarkerId makeMarkerId()
{
    const auto id = core::types::MarkerId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(core::types::MarkerId{});
}

inline core::types::LinkGroupId makeLinkGroupId()
{
    const auto id = core::types::LinkGroupId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(core::types::LinkGroupId{});
}

inline ProjectMetadata makeMetadata(std::string name = "Test Project",
                                    WallClockTime created = wallClock())
{
    const auto metadata = ProjectMetadata::create(
        std::move(name), created, core::types::Version{0, 1, 0});
    EXPECT_TRUE(metadata);
    return metadata.valueOr(ProjectMetadata{});
}

inline ProjectSettings makeSettings()
{
    const auto settings = ProjectSettings::create(
        core::video::SequenceConfig::defaultConfig());
    EXPECT_TRUE(settings);
    return settings.valueOr(ProjectSettings{});
}

inline core::video::SequenceConfig makeConfig()
{
    return core::video::SequenceConfig::defaultConfig();
}

inline keymist::media::MediaLocation makeLocation(
    std::string path = "C:/media/sample.mp4",
    keymist::media::MediaAvailability availability =
        keymist::media::MediaAvailability::Available)
{
    const auto location = keymist::media::MediaLocation::create(
        std::filesystem::path(path), std::filesystem::path(path),
        availability);
    EXPECT_TRUE(location);
    return location.valueOr(keymist::media::MediaLocation{});
}

inline keymist::media::MediaSource makeMediaSource(
    core::types::MediaSourceId id,
    keymist::media::MediaAvailability availability =
        keymist::media::MediaAvailability::Available,
    keymist::media::MediaCategory category =
        keymist::media::MediaCategory::Video,
    std::optional<core::types::TimeValue> duration = std::nullopt,
    keymist::media::MetadataStatus status =
        keymist::media::MetadataStatus::Detected,
    bool withVideoStream = true)
{
    keymist::media::MediaSourceInfo info;
    info.originalFileName = "sample.mp4";
    info.sourceType = keymist::media::MediaSourceType::LocalFile;
    info.category = category;
    info.location = makeLocation("C:/media/sample.mp4", availability);
    info.duration = duration;
    info.status = status;

    if (withVideoStream)
    {
        keymist::media::MediaStream stream;
        stream.index = 0;
        stream.type = keymist::media::StreamType::Video;
        stream.status = status;
        info.streams.push_back(stream);
    }

    const auto source = keymist::media::MediaSource::create(id, info);
    EXPECT_TRUE(source);
    return source.valueOr(keymist::media::MediaSource{});
}

inline void addSource(ProjectDocument &project,
                      keymist::media::MediaSource source)
{
    EXPECT_TRUE(project.mediaCatalog().addSource(std::move(source)));
}

inline MediaAsset makeAsset(core::types::MediaId id,
                            core::types::MediaBinId binId,
                            core::types::MediaSourceId sourceId,
                            std::string displayName = "Sample")
{
    MediaAssetInfo info;
    info.sourceId = sourceId;
    info.displayName = std::move(displayName);
    info.binId = binId;
    info.importedAt = wallClock();

    const auto asset = MediaAsset::create(id, info);
    EXPECT_TRUE(asset);
    return asset.valueOr(MediaAsset{});
}

inline Clip makeClip(core::types::MediaId mediaId, std::int64_t timelineStartTicks,
                     std::int64_t sourceStartTicks,
                     std::int64_t sourceEndTicks, std::string name = {},
                     ClipType type = ClipType::Video,
                     std::optional<core::types::LinkGroupId> linkGroup =
                         std::nullopt)
{
    const auto range = core::types::TimeRange::fromBounds(
        core::types::TimeValue::fromTicks(sourceStartTicks),
        core::types::TimeValue::fromTicks(sourceEndTicks));
    EXPECT_TRUE(range);

    const auto clip = Clip::create(
        mediaId, type, core::types::TimeValue::fromTicks(timelineStartTicks),
        range.valueOr(core::types::TimeRange{}), std::move(name), linkGroup);
    EXPECT_TRUE(clip);
    return clip.valueOr(Clip{});
}

inline Marker makeMarker(std::string name, std::int64_t positionTicks)
{
    const auto marker = Marker::create(
        std::move(name), core::types::TimeValue::fromTicks(positionTicks));
    EXPECT_TRUE(marker);
    return marker.valueOr(Marker{});
}

inline Track makeTrack(std::string name, TrackType type, std::uint32_t order)
{
    const auto track = Track::create(std::move(name), type, order);
    EXPECT_TRUE(track);
    return track.valueOr(Track{});
}

inline Sequence makeSequence(std::string name = "Sequence 1")
{
    const auto sequence = Sequence::create(std::move(name), makeConfig());
    EXPECT_TRUE(sequence);
    return sequence.valueOr(Sequence{});
}

inline ProjectDocument makeProject(std::string name = "Test Project")
{
    const auto project =
        ProjectDocument::createEmpty(std::move(name), wallClock(),
                                     core::types::Version{0, 1, 0});
    EXPECT_TRUE(project);
    return project.valueOr(ProjectDocument{});
}

} // namespace keymist::project::test_support
