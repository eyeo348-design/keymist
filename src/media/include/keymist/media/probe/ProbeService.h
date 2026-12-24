#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/media/probe/ProbeBackend.h"
#include "keymist/media/probe/ProbeCancellation.h"
#include "keymist/media/probe/ProbeError.h"
#include "keymist/media/probe/ProbeOptions.h"
#include "keymist/media/probe/ProbedMedia.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace keymist::media::probe
{

struct ProbeResult
{
    std::filesystem::path path;

    // Exactly one of media and failure is present after a completed attempt.
    std::optional<ProbedMedia> media;
    std::optional<ProbeFailure> failure;

    bool fromCache = false;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return media.has_value();
    }
};

struct ProbeBatchResult
{
    std::vector<ProbeResult> results;

    // True when cancellation stopped the batch before every path was attempted.
    bool cancelled = false;

    // Batch-level failure, such as exceeding the configured file limit. A
    // per-file failure is reported in results instead.
    std::optional<ProbeFailure> failure;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return !cancelled && !failure.has_value();
    }
};

struct ProbeProgress
{
    std::size_t completed = 0;
    std::size_t total = 0;
    std::filesystem::path currentPath;
};

// Progress callbacks run on a service worker thread, one file at a time within
// a task. They must not block indefinitely. Completion callbacks run on a
// worker thread after the task result is published. Neither callback may run
// after ProbeService destruction has returned: the destructor cancels work and
// joins all workers. A completion callback that has not started when shutdown
// begins is suppressed; a progress callback already running as part of a batch
// finishes before the destructor returns.
using ProbeProgressCallback = std::function<void(const ProbeProgress &)>;
using ProbeCompletionCallback = std::function<void(const ProbeBatchResult &)>;

struct ProbeTaskState;
class ProbeService;

// A handle to one asynchronous batch. The handle may outlive the service; if
// the service is destroyed first, the task is cancelled and wait() still
// returns a terminated batch instead of blocking forever.
class ProbeTask final
{
public:
    ProbeTask() = default;

    void cancel() noexcept;

    [[nodiscard]] bool isCancellationRequested() const noexcept;

    [[nodiscard]] bool isDone() const noexcept;

    // Blocks until the task finishes. May be called more than once; every call
    // returns the same result. Do not call from the service's own worker
    // threads while holding service locks.
    [[nodiscard]] ProbeBatchResult wait();

private:
    friend class ProbeService;

    explicit ProbeTask(std::shared_ptr<ProbeTaskState> state)
        : state_(std::move(state))
    {
    }

    std::shared_ptr<ProbeTaskState> state_;
};

// Configuration for a ProbeService. Kept at namespace scope because its
// default member initializers cannot be used from a default argument of the
// enclosing ProbeService class on GCC and Clang; ProbeService::Config remains
// an alias so existing callers keep the same spelling and aggregate usage.
struct ProbeServiceConfig
{
    std::size_t workerThreads = 2;
    std::size_t maxQueuedTasks = 32;
    std::size_t maxBatchFiles = 256;
    bool cacheEnabled = true;
    std::size_t cacheEntries = 128;
};

// Owns a backend, a worker pool, and a small result cache. One service can be
// shared by an application; it contains no global state. Concurrency is bounded
// by the worker count, and the pending-task queue is bounded by maxQueuedTasks.
// Each file has its own timeout. A batch is processed sequentially inside one
// worker, so a single huge batch cannot starve every other batch; the overall
// batch size is also bounded.
class ProbeService final
{
public:
    using Config = ProbeServiceConfig;

    explicit ProbeService(std::unique_ptr<ProbeBackend> backend,
                          Config config = {});
    ~ProbeService();

    ProbeService(const ProbeService &) = delete;
    ProbeService &operator=(const ProbeService &) = delete;
    ProbeService(ProbeService &&) = delete;
    ProbeService &operator=(ProbeService &&) = delete;

    // Synchronous probing on the calling thread. The caller decides whether
    // that thread is a GUI thread; the asynchronous API is the non-blocking
    // path.
    [[nodiscard]] ProbeResult
    probeOne(const std::filesystem::path &path,
             const ProbeOptions &options = {});

    // Synchronous bounded batch on the calling thread. Progress is reported
    // after each completed file.
    [[nodiscard]] ProbeBatchResult
    probeBatch(std::span<const std::filesystem::path> paths,
               const ProbeOptions &options = {},
               const ProbeProgressCallback &progress = {});

    // Queues an asynchronous bounded batch. Returns a failure when the queue is
    // full, the batch exceeds Config::maxBatchFiles, or the options are
    // invalid. The completion callback may be empty.
    [[nodiscard]] core::errors::Result<std::shared_ptr<ProbeTask>, ProbeFailure>
    probeAsync(std::vector<std::filesystem::path> paths,
               ProbeOptions options = {},
               ProbeCompletionCallback completion = {},
               ProbeProgressCallback progress = {});

    void clearCache() noexcept;

    [[nodiscard]] std::size_t cacheSize() const noexcept;

    [[nodiscard]] ProbeBackend &backend() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace keymist::media::probe
