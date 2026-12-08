#include "keymist/media/probe/ProbeCache.h"

#include "ProbeSupport.h"

#include <algorithm>
#include <utility>

namespace keymist::media::probe
{

namespace
{

std::string depthToken(ProbeDepth depth)
{
    return std::string(toString(depth));
}

} // namespace

ProbeCache::ProbeCache(std::size_t maxEntries)
    : maxEntries_(std::max<std::size_t>(maxEntries, 1))
{
}

std::string ProbeCache::makeKey(const std::filesystem::path &path,
                                const std::string &backendIdentifier,
                                const std::string &backendVersion,
                                ProbeDepth depth)
{
    std::string key = detail::pathToUtf8(path);
    key.push_back('\0');
    key.append(backendIdentifier);
    key.push_back('\0');
    key.append(backendVersion);
    key.push_back('\0');
    key.append(depthToken(depth));
    return key;
}

bool ProbeCache::isSameFile(const MediaFileIdentity &cached,
                            const MediaFileIdentity &current) noexcept
{
    // Both observations are required. A missing mtime or size cannot prove the
    // file is unchanged, so the entry is treated as stale instead of trusted.
    if (!cached.sizeBytes.has_value() || !current.sizeBytes.has_value() ||
        !cached.lastModified.has_value() || !current.lastModified.has_value())
    {
        return false;
    }

    return *cached.sizeBytes == *current.sizeBytes &&
           *cached.lastModified == *current.lastModified;
}

std::optional<ProbedMedia>
ProbeCache::find(const std::filesystem::path &path,
                 const std::string &backendIdentifier,
                 const std::string &backendVersion, ProbeDepth depth,
                 const MediaFileIdentity &currentIdentity)
{
    std::lock_guard<std::mutex> lock(mutex_);

    const std::string key =
        makeKey(path, backendIdentifier, backendVersion, depth);
    const auto found = index_.find(key);

    if (found == index_.end())
    {
        ++statistics_.misses;
        return std::nullopt;
    }

    if (!isSameFile(found->second->identity, currentIdentity))
    {
        entries_.erase(found->second);
        index_.erase(found);
        ++statistics_.invalidations;
        ++statistics_.misses;
        return std::nullopt;
    }

    // Move the entry to the front: the list is ordered most-recently-used first.
    if (found->second != entries_.begin())
    {
        entries_.splice(entries_.begin(), entries_, found->second);
    }

    ++statistics_.hits;
    return found->second->media;
}

void ProbeCache::store(const std::filesystem::path &path,
                       std::string backendIdentifier, std::string backendVersion,
                       ProbeDepth depth, const MediaFileIdentity &identity,
                       ProbedMedia media)
{
    std::lock_guard<std::mutex> lock(mutex_);

    const std::string key =
        makeKey(path, backendIdentifier, backendVersion, depth);
    const auto found = index_.find(key);

    if (found != index_.end())
    {
        found->second->path = path;
        found->second->identity = identity;
        found->second->media = std::move(media);
        entries_.splice(entries_.begin(), entries_, found->second);
        return;
    }

    Entry entry;
    entry.key = key;
    entry.path = path;
    entry.backendIdentifier = std::move(backendIdentifier);
    entry.backendVersion = std::move(backendVersion);
    entry.depth = depth;
    entry.identity = identity;
    entry.media = std::move(media);

    entries_.push_front(std::move(entry));
    index_[key] = entries_.begin();

    evictIfNeeded();
}

void ProbeCache::evictIfNeeded()
{
    while (entries_.size() > maxEntries_ && !entries_.empty())
    {
        const auto last = std::prev(entries_.end());
        index_.erase(last->key);
        entries_.erase(last);
        ++statistics_.evictions;
    }
}

void ProbeCache::clear() noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
    index_.clear();
    statistics_ = ProbeCacheStatistics{};
}

std::size_t ProbeCache::size() const noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.size();
}

ProbeCacheStatistics ProbeCache::statistics() const noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);
    ProbeCacheStatistics result = statistics_;
    result.entries = entries_.size();
    return result;
}

} // namespace keymist::media::probe
