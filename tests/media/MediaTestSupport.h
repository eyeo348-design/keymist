#pragma once

#include "keymist/core/types/Ids.h"
#include "keymist/core/types/TimeValue.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/MediaSource.h"
#include "keymist/media/MediaTypes.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace keymist::media::test_support
{

inline core::types::MediaSourceId makeSourceId()
{
    const auto id = core::types::MediaSourceId::generate();
    EXPECT_TRUE(id);
    return id.valueOr(core::types::MediaSourceId{});
}

inline MediaLocation makeLocation(
    std::string path = "C:/media/sample.mp4",
    MediaAvailability availability = MediaAvailability::Available)
{
    const auto location = MediaLocation::create(
        std::filesystem::path(path), std::filesystem::path(path),
        availability);
    EXPECT_TRUE(location);
    return location.valueOr(MediaLocation{});
}

inline MediaSourceInfo makeInfo(
    MediaCategory category = MediaCategory::Video,
    MediaAvailability availability = MediaAvailability::Available,
    std::optional<core::types::TimeValue> duration = std::nullopt,
    MetadataStatus status = MetadataStatus::Detected)
{
    MediaSourceInfo info;
    info.originalFileName = "sample.mp4";
    info.sourceType = MediaSourceType::LocalFile;
    info.category = category;
    info.location = makeLocation("C:/media/sample.mp4", availability);
    info.duration = duration;
    info.status = status;
    return info;
}

inline MediaSource makeSource(core::types::MediaSourceId id,
                              MediaSourceInfo info)
{
    const auto source = MediaSource::create(id, std::move(info));
    EXPECT_TRUE(source);
    return source.valueOr(MediaSource{});
}

inline MediaSource makeSource(MediaSourceInfo info)
{
    const auto source = MediaSource::create(std::move(info));
    EXPECT_TRUE(source);
    return source.valueOr(MediaSource{});
}

} // namespace keymist::media::test_support
