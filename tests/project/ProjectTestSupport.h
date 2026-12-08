#pragma once

#include "keymist/core/types/TimeRange.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/core/types/Version.h"
#include "keymist/project/Clip.h"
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

inline core::types::MediaBinId makeBinId()
{
    const auto id = core::types::MediaBinId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(core::types::MediaBinId{});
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

inline MediaReference makeReference(std::string path = "C:/media/sample.mp4",
                                    MediaAvailability availability =
                                        MediaAvailability::Available)
{
    const auto reference = MediaReference::create(
        std::filesystem::path(path), std::filesystem::path(path),
        availability);
    EXPECT_TRUE(reference);
    return reference.valueOr(MediaReference{});
}

inline MediaAsset makeAsset(
    core::types::MediaId id, core::types::MediaBinId binId,
    MediaType type = MediaType::Video,
    std::optional<core::types::TimeValue> duration = std::nullopt,
    MediaAvailability availability = MediaAvailability::Available)
{
    MediaAssetInfo info;
    info.originalFileName = "sample.mp4";
    info.displayName = "Sample";
    info.type = type;
    info.reference = makeReference("C:/media/sample.mp4", availability);
    info.binId = binId;
    info.importedAt = wallClock();
    info.sourceMetadata.duration = duration;

    const auto asset = MediaAsset::create(id, info);
    EXPECT_TRUE(asset);
    return asset.valueOr(MediaAsset{});
}

inline Clip makeClip(core::types::MediaId mediaId, std::int64_t timelineStartTicks,
                     std::int64_t sourceStartTicks,
                     std::int64_t sourceEndTicks,
                     std::string name = {})
{
    const auto range = core::types::TimeRange::fromBounds(
        core::types::TimeValue::fromTicks(sourceStartTicks),
        core::types::TimeValue::fromTicks(sourceEndTicks));
    EXPECT_TRUE(range);

    const auto clip = Clip::create(
        mediaId, core::types::TimeValue::fromTicks(timelineStartTicks),
        range.valueOr(core::types::TimeRange{}), std::move(name));
    EXPECT_TRUE(clip);
    return clip.valueOr(Clip{});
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
