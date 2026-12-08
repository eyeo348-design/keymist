#include "keymist/media/probe/ProbeCache.h"

#include "ProbeTestSupport.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>

namespace keymist::media::probe
{
namespace
{

MediaFileIdentity identity(std::uint64_t size, std::int64_t seconds)
{
    MediaFileIdentity value;
    value.sizeBytes = size;
    value.lastModified = std::chrono::system_clock::time_point(
        std::chrono::seconds(seconds));
    value.canonicalPath = "C:/media/clip.mp4";
    return value;
}

ProbedMedia mediaFor(const std::string &version)
{
    ProbedMedia media;
    media.category = MediaCategory::Video;
    media.status = MetadataStatus::Detected;
    media.provenance.backendVersion = version;
    return media;
}

TEST(ProbeCache, ReturnsStoredResultForMatchingIdentity)
{
    ProbeCache cache(4);
    const std::filesystem::path path = "C:/media/clip.mp4";
    const MediaFileIdentity current = identity(100, 1000);

    cache.store(path, "ffprobe", "6.0", ProbeDepth::Basic, current,
                mediaFor("6.0"));

    const auto found =
        cache.find(path, "ffprobe", "6.0", ProbeDepth::Basic, current);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->category, MediaCategory::Video);

    const ProbeCacheStatistics statistics = cache.statistics();
    EXPECT_EQ(statistics.hits, 1u);
    EXPECT_EQ(statistics.misses, 0u);
}

TEST(ProbeCache, MissesForDifferentDepthVersionOrPath)
{
    ProbeCache cache(4);
    const std::filesystem::path path = "C:/media/clip.mp4";
    const MediaFileIdentity current = identity(100, 1000);

    cache.store(path, "ffprobe", "6.0", ProbeDepth::Basic, current,
                mediaFor("6.0"));

    EXPECT_FALSE(
        cache.find(path, "ffprobe", "6.0", ProbeDepth::Extended, current));
    EXPECT_FALSE(
        cache.find(path, "ffprobe", "6.1", ProbeDepth::Basic, current));
    EXPECT_FALSE(cache.find("C:/media/other.mp4", "ffprobe", "6.0",
                            ProbeDepth::Basic, current));
}

TEST(ProbeCache, InvalidatesWhenSizeOrModificationTimeChanges)
{
    ProbeCache cache(4);
    const std::filesystem::path path = "C:/media/clip.mp4";
    const MediaFileIdentity original = identity(100, 1000);

    cache.store(path, "ffprobe", "6.0", ProbeDepth::Basic, original,
                mediaFor("6.0"));

    EXPECT_FALSE(cache.find(path, "ffprobe", "6.0", ProbeDepth::Basic,
                            identity(101, 1000)));
    EXPECT_EQ(cache.size(), 0u);

    cache.store(path, "ffprobe", "6.0", ProbeDepth::Basic, original,
                mediaFor("6.0"));

    EXPECT_FALSE(cache.find(path, "ffprobe", "6.0", ProbeDepth::Basic,
                            identity(100, 1001)));
    EXPECT_EQ(cache.size(), 0u);
}

TEST(ProbeCache, DoesNotTrustIncompleteIdentity)
{
    ProbeCache cache(4);
    const std::filesystem::path path = "C:/media/clip.mp4";

    MediaFileIdentity incomplete;
    incomplete.canonicalPath = "C:/media/clip.mp4";

    cache.store(path, "ffprobe", "6.0", ProbeDepth::Basic, incomplete,
                mediaFor("6.0"));

    EXPECT_FALSE(cache.find(path, "ffprobe", "6.0", ProbeDepth::Basic,
                            incomplete));
}

TEST(ProbeCache, EvictsLeastRecentlyUsedEntry)
{
    ProbeCache cache(2);

    cache.store("a", "ffprobe", "6.0", ProbeDepth::Basic, identity(1, 1),
                mediaFor("6.0"));
    cache.store("b", "ffprobe", "6.0", ProbeDepth::Basic, identity(2, 2),
                mediaFor("6.0"));

    // Touch "a" so "b" becomes the least recently used entry.
    ASSERT_TRUE(cache.find("a", "ffprobe", "6.0", ProbeDepth::Basic,
                           identity(1, 1)));

    cache.store("c", "ffprobe", "6.0", ProbeDepth::Basic, identity(3, 3),
                mediaFor("6.0"));

    EXPECT_EQ(cache.size(), 2u);
    EXPECT_TRUE(cache.find("a", "ffprobe", "6.0", ProbeDepth::Basic,
                           identity(1, 1)));
    EXPECT_FALSE(cache.find("b", "ffprobe", "6.0", ProbeDepth::Basic,
                            identity(2, 2)));
    EXPECT_TRUE(cache.find("c", "ffprobe", "6.0", ProbeDepth::Basic,
                           identity(3, 3)));
}

TEST(ProbeCache, ClearResetsEntriesAndStatistics)
{
    ProbeCache cache(4);
    cache.store("a", "ffprobe", "6.0", ProbeDepth::Basic, identity(1, 1),
                mediaFor("6.0"));
    cache.clear();

    EXPECT_EQ(cache.size(), 0u);
    const ProbeCacheStatistics statistics = cache.statistics();
    EXPECT_EQ(statistics.entries, 0u);
    EXPECT_EQ(statistics.hits, 0u);
    EXPECT_EQ(statistics.misses, 0u);
}

} // namespace
} // namespace keymist::media::probe
