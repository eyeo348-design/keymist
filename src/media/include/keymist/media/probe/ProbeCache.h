#pragma once

#include "keymist/media/MediaLocation.h"
#include "keymist/media/probe/ProbedMedia.h"
#include "keymist/media/probe/ProbeOptions.h"

#include <cstddef>
#include <filesystem>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace keymist::media::probe
{

struct ProbeCacheStatistics
{
    std::size_t entries = 0;
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t evictions = 0;
    std::size_t invalidations = 0;
};

// A small in-memory cache for successful normalized probe results.
//
// Identity is (absolute path, backend identifier, backend version, probe depth).
// Freshness is checked with size and last-modified observations supplied by the
// caller; the cache never reads, hashes, or fingerprints a file. A replacement
// that changes size or mtime is therefore detected on the next lookup. A
// replacement that preserves both can only be detected by a caller-provided
// fingerprint, which this cache deliberately does not compute.
//
// The cache is bounded and thread-safe. It is owned by ProbeService; callers
// never receive mutable references to cached values.
class ProbeCache final
{
public:
    explicit ProbeCache(std::size_t maxEntries = 128);

    [[nodiscard]] std::optional<ProbedMedia>
    find(const std::filesystem::path &path, const std::string &backendIdentifier,
         const std::string &backendVersion, ProbeDepth depth,
         const MediaFileIdentity &currentIdentity);

    void store(const std::filesystem::path &path,
               std::string backendIdentifier, std::string backendVersion,
               ProbeDepth depth, const MediaFileIdentity &identity,
               ProbedMedia media);

    void clear() noexcept;

    [[nodiscard]] std::size_t size() const noexcept;

    [[nodiscard]] ProbeCacheStatistics statistics() const noexcept;

private:
    struct Entry
    {
        std::string key;
        std::filesystem::path path;
        std::string backendIdentifier;
        std::string backendVersion;
        ProbeDepth depth = ProbeDepth::Basic;
        MediaFileIdentity identity;
        ProbedMedia media;
    };

    using EntryList = std::list<Entry>;
    using Index = std::unordered_map<std::string, EntryList::iterator>;

    [[nodiscard]] static std::string makeKey(
        const std::filesystem::path &path, const std::string &backendIdentifier,
        const std::string &backendVersion, ProbeDepth depth);

    [[nodiscard]] static bool isSameFile(const MediaFileIdentity &cached,
                                         const MediaFileIdentity &current) noexcept;

    void evictIfNeeded();

    mutable std::mutex mutex_;
    std::size_t maxEntries_ = 128;
    EntryList entries_;
    Index index_;
    ProbeCacheStatistics statistics_;
};

} // namespace keymist::media::probe
