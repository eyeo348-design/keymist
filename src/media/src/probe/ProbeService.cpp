#include "keymist/media/probe/ProbeService.h"

#include "ProbeSupport.h"

#include "keymist/core/logging/Logger.h"
#include "keymist/media/probe/ProbeCache.h"
#include "keymist/media/probe/ProbeNormalizer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <fstream>
#include <future>
#include <mutex>
#include <system_error>
#include <thread>
#include <unordered_set>
#include <utility>

namespace keymist::media::probe
{

struct ProbeTaskState
{
    ProbeTaskState() : future(promise.get_future().share())
    {
    }

    ProbeCancellationSource cancellation;
    std::promise<ProbeBatchResult> promise;
    std::shared_future<ProbeBatchResult> future;
    std::atomic<bool> done{false};
};

namespace
{

ProbeResult failureResult(const std::filesystem::path &path, ProbeFailure failure)
{
    ProbeResult result;
    result.path = path;
    result.failure = std::move(failure);
    return result;
}

ProbeFailureKind classifyFileError(const std::error_code &error)
{
    if (error == std::errc::no_such_file_or_directory ||
        error == std::errc::not_a_directory)
    {
        return ProbeFailureKind::FileNotFound;
    }

    if (error == std::errc::permission_denied)
    {
        return ProbeFailureKind::AccessDenied;
    }

    return ProbeFailureKind::FileReadFailed;
}

ProbeFailure batchFailure(ProbeFailureKind kind, std::string message,
                          std::string detail)
{
    return makeProbeFailure(kind, std::filesystem::path(), std::move(message),
                            std::move(detail));
}

// Converts a filesystem observation to the shared wall clock. The clock offset
// is sampled once, so repeated conversions of an unchanged file produce the
// same value. Sampling now() on every conversion would introduce small drift
// and make unchanged files look modified to the cache.
std::chrono::system_clock::time_point
toSystemClock(std::filesystem::file_time_type time)
{
    static const auto offset =
        std::filesystem::file_time_type::clock::now().time_since_epoch() -
        std::chrono::system_clock::now().time_since_epoch();

    return std::chrono::system_clock::time_point(
        std::chrono::duration_cast<std::chrono::system_clock::duration>(
            time.time_since_epoch() - offset));
}

} // namespace

struct ProbeService::Impl
{
    struct Job
    {
        std::shared_ptr<ProbeTaskState> state;
        std::vector<std::filesystem::path> paths;
        ProbeOptions options;
        ProbeCompletionCallback completion;
        ProbeProgressCallback progress;
    };

    Impl(std::unique_ptr<ProbeBackend> backendValue, Config configuration)
        : backend(std::move(backendValue)),
          config(configuration),
          cache(std::max<std::size_t>(configuration.cacheEntries, 1)),
          alive(std::make_shared<std::atomic<bool>>(true))
    {
        config.workerThreads =
            std::clamp<std::size_t>(config.workerThreads, 1, 32);
        config.maxQueuedTasks =
            std::clamp<std::size_t>(config.maxQueuedTasks, 1, 4096);
        config.maxBatchFiles =
            std::clamp<std::size_t>(config.maxBatchFiles, 1, 4096);

        workers.reserve(config.workerThreads);

        for (std::size_t index = 0; index < config.workerThreads; ++index)
        {
            workers.emplace_back([this] { workerLoop(); });
        }
    }

    ~Impl()
    {
        alive->store(false, std::memory_order_release);

        std::deque<Job> pending;
        std::vector<std::shared_ptr<ProbeTaskState>> activeStates;

        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
            pending.swap(queue);

            for (ProbeTaskState *state : active)
            {
                if (state != nullptr)
                {
                    state->cancellation.cancel();
                }
            }
        }

        condition.notify_all();

        // Pending tasks have not started. Publish a terminated result so a
        // handle that outlives the service never blocks forever. Completion
        // callbacks are suppressed because shutdown has begun.
        for (Job &job : pending)
        {
            job.state->cancellation.cancel();
            ProbeBatchResult result;
            result.cancelled = true;
            result.failure = batchFailure(
                ProbeFailureKind::Cancelled, "Probe service is shutting down",
                "the task was cancelled before it started");
            job.state->done.store(true, std::memory_order_release);
            job.state->promise.set_value(std::move(result));
        }

        for (std::thread &worker : workers)
        {
            if (worker.joinable())
            {
                worker.join();
            }
        }
    }

    [[nodiscard]] ProbeResult
    runOne(const std::filesystem::path &path, const ProbeOptions &options,
           const ProbeCancellationToken &cancellation)
    {
        if (cancellation.isCancellationRequested())
        {
            return failureResult(
                path, makeProbeFailure(ProbeFailureKind::Cancelled, path,
                                       "Probe operation was cancelled",
                                       "cancellation was requested before the "
                                       "file was inspected"));
        }

        if (path.empty())
        {
            return failureResult(
                path, makeProbeFailure(ProbeFailureKind::InvalidRequest, path,
                                       "Invalid probe request",
                                       "the path is empty"));
        }

        if (!isValidProbeOptions(options))
        {
            return failureResult(
                path, makeProbeFailure(
                          ProbeFailureKind::InvalidRequest, path,
                          "Invalid probe options",
                          "one or more probe limits are outside their allowed "
                          "range"));
        }

        if (backend == nullptr)
        {
            return failureResult(
                path, makeProbeFailure(
                          ProbeFailureKind::BackendInitializationFailed, path,
                          "No probe backend is configured",
                          "the service owns no backend implementation"));
        }

        std::error_code error;
        const std::filesystem::file_status fileStatus =
            std::filesystem::status(path, error);

        if (error)
        {
            const ProbeFailureKind kind = classifyFileError(error);
            return failureResult(
                path,
                makeProbeFailure(kind, path,
                                 kind == ProbeFailureKind::FileNotFound
                                     ? "Media file was not found"
                                     : "Media file cannot be read",
                                 error.message()));
        }

        if (!std::filesystem::exists(fileStatus))
        {
            return failureResult(
                path, makeProbeFailure(ProbeFailureKind::FileNotFound, path,
                                       "Media file was not found",
                                       "the path does not exist"));
        }

        if (!std::filesystem::is_regular_file(fileStatus))
        {
            return failureResult(
                path, makeProbeFailure(ProbeFailureKind::InvalidRequest, path,
                                       "Media path is not a regular file",
                                       "directories and special files cannot be "
                                       "probed"));
        }

        MediaFileIdentity identity;

        const std::uintmax_t size = std::filesystem::file_size(path, error);

        if (error)
        {
            const ProbeFailureKind kind = classifyFileError(error);
            return failureResult(
                path, makeProbeFailure(kind, path,
                                       "Media file size cannot be read",
                                       error.message()));
        }

        identity.sizeBytes = static_cast<std::uint64_t>(size);

        error.clear();
        const std::filesystem::file_time_type modified =
            std::filesystem::last_write_time(path, error);

        if (!error)
        {
            identity.lastModified = toSystemClock(modified);
        }

        error.clear();
        const std::filesystem::path canonical =
            std::filesystem::weakly_canonical(path, error);

        if (!error)
        {
            identity.canonicalPath = detail::pathToUtf8(canonical);
        }
        else
        {
            identity.canonicalPath = detail::pathToUtf8(path);
        }

        // Verify readability before starting a backend. This is a cheap open,
        // not a read of the media payload.
        {
            std::ifstream probe(path, std::ios::binary);

            if (!probe)
            {
                return failureResult(
                    path, makeProbeFailure(ProbeFailureKind::AccessDenied, path,
                                           "Media file cannot be opened",
                                           "the process cannot read the file"));
            }
        }

        const std::string backendIdentifier(backend->identifier());
        const std::string backendVersion = backend->version();

        if (options.useCache && config.cacheEnabled)
        {
            std::optional<ProbedMedia> cached =
                cache.find(canonical, backendIdentifier, backendVersion,
                           options.depth, identity);

            if (cached.has_value())
            {
                KEYMIST_LOG_DEBUG("Probe cache hit for {}",
                                  detail::pathToUtf8(path));

                ProbeResult result;
                result.path = path;
                result.media = std::move(cached);
                result.fromCache = true;
                return result;
            }
        }

        if (cancellation.isCancellationRequested())
        {
            return failureResult(
                path, makeProbeFailure(ProbeFailureKind::Cancelled, path,
                                       "Probe operation was cancelled",
                                       "cancellation was requested before the "
                                       "backend ran"));
        }

        ProbeBackendRequest request;
        request.path = path;
        request.depth = options.depth;
        request.timeout = options.timeout;
        request.maxOutputBytes = options.maxOutputBytes;
        request.maxStreams = options.maxStreams;

        KEYMIST_LOG_DEBUG("Probing media {} with {} ({})",
                          detail::pathToUtf8(path), backendIdentifier,
                          backendVersion);

        auto response = backend->probe(request, cancellation);

        if (!response)
        {
            ProbeFailure failure = response.error();
            failure.path = path;

            KEYMIST_LOG_WARN("Media probe failed for {}: {}",
                             detail::pathToUtf8(path),
                             toString(failure.kind));

            return failureResult(path, std::move(failure));
        }

        if (cancellation.isCancellationRequested())
        {
            return failureResult(
                path, makeProbeFailure(ProbeFailureKind::Cancelled, path,
                                       "Probe operation was cancelled",
                                       "cancellation was requested after the "
                                       "backend returned"));
        }

        ProbeNormalizationContext context;
        context.path = path;
        context.fileIdentity = identity;
        context.depth = options.depth;
        context.backendIdentifier = backendIdentifier;
        context.backendVersion = backendVersion;
        context.maxStreams = options.maxStreams;
        context.maxJsonDepth = options.maxJsonDepth;
        context.probedAt = std::chrono::system_clock::now();

        ProbeBackendResponse &responseValue = response.value();
        ProbeResult result;
        result.path = path;

        if (responseValue.media.has_value())
        {
            ProbedMedia media = std::move(*responseValue.media);

            if (media.streams.empty())
            {
                return failureResult(
                    path,
                    makeProbeFailure(
                        ProbeFailureKind::MissingMetadata, path,
                        "No usable stream metadata was found",
                        "the backend returned a result without streams"));
            }

            if (media.streams.size() > options.maxStreams)
            {
                return failureResult(
                    path,
                    makeProbeFailure(
                        ProbeFailureKind::ResourceExhausted, path,
                        "Probe output exceeds the stream limit",
                        std::to_string(media.streams.size()) +
                            " streams were returned; " +
                            std::to_string(options.maxStreams) +
                            " are allowed"));
            }

            // Identity, provenance, and the observation time are trusted
            // service observations, never backend-supplied values.
            for (const MediaStream &stream : media.streams)
            {
                if (!stream.isValid())
                {
                    return failureResult(
                        path,
                        makeProbeFailure(
                            ProbeFailureKind::InvalidOutput, path,
                            "Media stream metadata is invalid",
                            "a stream returned by the backend failed its own "
                            "invariants",
                            stream.index));
                }
            }

            media.fileIdentity = identity;
            media.provenance.backendIdentifier = backendIdentifier;
            media.provenance.backendVersion = backendVersion;
            media.provenance.depth = options.depth;
            media.provenance.probedAt = context.probedAt;

            result.media = std::move(media);
        }
        else
        {
            auto normalized =
                normalizeFfprobeJson(responseValue.payload, context);

            if (!normalized)
            {
                ProbeFailure failure = normalized.error();
                failure.path = path;

                KEYMIST_LOG_WARN("Media probe normalization failed for {}: {}",
                                 detail::pathToUtf8(path),
                                 toString(failure.kind));

                return failureResult(path, std::move(failure));
            }

            result.media = std::move(normalized).value();
        }

        if (options.useCache && config.cacheEnabled)
        {
            cache.store(canonical, backendIdentifier, backendVersion,
                        options.depth, identity, *result.media);
        }

        return result;
    }

    [[nodiscard]] ProbeBatchResult
    runBatch(const std::vector<std::filesystem::path> &paths,
             const ProbeOptions &options, const ProbeCancellationToken &cancellation,
             const ProbeProgressCallback &progress)
    {
        ProbeBatchResult batch;

        if (paths.size() > config.maxBatchFiles)
        {
            batch.failure = batchFailure(
                ProbeFailureKind::ResourceExhausted,
                "Probe batch exceeds the configured file limit",
                std::to_string(paths.size()) + " files were requested; " +
                    std::to_string(config.maxBatchFiles) + " are allowed");
            return batch;
        }

        if (!isValidProbeOptions(options))
        {
            batch.failure = batchFailure(ProbeFailureKind::InvalidRequest,
                                         "Invalid probe options",
                                         "one or more probe limits are outside "
                                         "their allowed range");
            return batch;
        }

        batch.results.reserve(paths.size());

        for (std::size_t index = 0; index < paths.size(); ++index)
        {
            if (cancellation.isCancellationRequested())
            {
                batch.cancelled = true;
                break;
            }

            batch.results.push_back(runOne(paths[index], options, cancellation));

            if (progress)
            {
                try
                {
                    progress(ProbeProgress{index + 1, paths.size(),
                                           paths[index]});
                }
                catch (...)
                {
                    KEYMIST_LOG_WARN(
                        "A probe progress callback threw an exception");
                }
            }
        }

        if (cancellation.isCancellationRequested() &&
            batch.results.size() < paths.size())
        {
            batch.cancelled = true;
        }

        return batch;
    }

    void workerLoop()
    {
        for (;;)
        {
            Job job;

            {
                std::unique_lock<std::mutex> lock(mutex);
                condition.wait(lock, [this] {
                    return stopping || !queue.empty();
                });

                if (queue.empty())
                {
                    if (stopping)
                    {
                        return;
                    }

                    continue;
                }

                job = std::move(queue.front());
                queue.pop_front();
                active.insert(job.state.get());
            }

            ProbeBatchResult result;

            try
            {
                result = runBatch(job.paths, job.options,
                                  job.state->cancellation.token(), job.progress);
            }
            catch (const std::exception &exception)
            {
                result.failure = batchFailure(
                    ProbeFailureKind::InternalFailure,
                    "Probe task failed unexpectedly", exception.what());
            }
            catch (...)
            {
                result.failure = batchFailure(
                    ProbeFailureKind::InternalFailure,
                    "Probe task failed unexpectedly",
                    "an unknown exception escaped the probe worker");
            }

            job.state->done.store(true, std::memory_order_release);
            job.state->promise.set_value(result);

            if (job.completion && alive->load(std::memory_order_acquire))
            {
                try
                {
                    job.completion(result);
                }
                catch (...)
                {
                    KEYMIST_LOG_WARN(
                        "A probe completion callback threw an exception");
                }
            }

            {
                std::lock_guard<std::mutex> lock(mutex);
                active.erase(job.state.get());
            }
        }
    }

    std::unique_ptr<ProbeBackend> backend;
    Config config;
    ProbeCache cache;
    std::shared_ptr<std::atomic<bool>> alive;

    std::mutex mutex;
    std::condition_variable condition;
    std::deque<Job> queue;
    std::unordered_set<ProbeTaskState *> active;
    std::vector<std::thread> workers;
    bool stopping = false;
};

ProbeService::ProbeService(std::unique_ptr<ProbeBackend> backend,
                           Config config)
    : impl_(std::make_unique<Impl>(std::move(backend), config))
{
}

ProbeService::~ProbeService() = default;

ProbeResult ProbeService::probeOne(const std::filesystem::path &path,
                                   const ProbeOptions &options)
{
    return impl_->runOne(path, options, ProbeCancellationToken{});
}

ProbeBatchResult
ProbeService::probeBatch(std::span<const std::filesystem::path> paths,
                         const ProbeOptions &options,
                         const ProbeProgressCallback &progress)
{
    std::vector<std::filesystem::path> batch(paths.begin(), paths.end());
    return impl_->runBatch(batch, options, ProbeCancellationToken{}, progress);
}

core::errors::Result<std::shared_ptr<ProbeTask>, ProbeFailure>
ProbeService::probeAsync(std::vector<std::filesystem::path> paths,
                         ProbeOptions options,
                         ProbeCompletionCallback completion,
                         ProbeProgressCallback progress)
{
    if (paths.size() > impl_->config.maxBatchFiles)
    {
        return core::errors::Result<std::shared_ptr<ProbeTask>,
                                   ProbeFailure>::failure(batchFailure(
            ProbeFailureKind::ResourceExhausted,
            "Probe batch exceeds the configured file limit",
            std::to_string(paths.size()) + " files were requested; " +
                std::to_string(impl_->config.maxBatchFiles) + " are allowed"));
    }

    if (!isValidProbeOptions(options))
    {
        return core::errors::Result<std::shared_ptr<ProbeTask>,
                                   ProbeFailure>::failure(batchFailure(
            ProbeFailureKind::InvalidRequest, "Invalid probe options",
            "one or more probe limits are outside their allowed range"));
    }

    auto state = std::make_shared<ProbeTaskState>();

    Impl::Job job;
    job.state = state;
    job.paths = std::move(paths);
    job.options = options;
    job.completion = std::move(completion);
    job.progress = std::move(progress);

    {
        std::lock_guard<std::mutex> lock(impl_->mutex);

        if (impl_->stopping)
        {
            return core::errors::Result<std::shared_ptr<ProbeTask>,
                                       ProbeFailure>::failure(batchFailure(
                ProbeFailureKind::ResourceExhausted,
                "Probe service is shutting down",
                "new tasks are not accepted during shutdown"));
        }

        if (impl_->queue.size() >= impl_->config.maxQueuedTasks)
        {
            return core::errors::Result<std::shared_ptr<ProbeTask>,
                                       ProbeFailure>::failure(batchFailure(
                ProbeFailureKind::ResourceExhausted,
                "Probe task queue is full",
                "the bounded task queue has reached its configured limit"));
        }

        impl_->queue.push_back(std::move(job));
    }

    impl_->condition.notify_one();

    return core::errors::Result<std::shared_ptr<ProbeTask>,
                               ProbeFailure>::success(
        std::shared_ptr<ProbeTask>(new ProbeTask(std::move(state))));
}

void ProbeService::clearCache() noexcept
{
    impl_->cache.clear();
}

std::size_t ProbeService::cacheSize() const noexcept
{
    return impl_->cache.size();
}

ProbeBackend &ProbeService::backend() noexcept
{
    return *impl_->backend;
}

void ProbeTask::cancel() noexcept
{
    if (state_)
    {
        state_->cancellation.cancel();
    }
}

bool ProbeTask::isCancellationRequested() const noexcept
{
    return state_ && state_->cancellation.isCancellationRequested();
}

bool ProbeTask::isDone() const noexcept
{
    return state_ && state_->done.load(std::memory_order_acquire);
}

ProbeBatchResult ProbeTask::wait()
{
    if (!state_)
    {
        return ProbeBatchResult{};
    }

    return state_->future.get();
}

} // namespace keymist::media::probe
