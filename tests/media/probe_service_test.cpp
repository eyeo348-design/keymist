#include "ProbeTestSupport.h"

#include "TemporaryDirectory.h"

#include "keymist/media/probe/ProbeService.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace keymist::media::probe
{
namespace
{

using keymist::test::TemporaryDirectory;
using test_support::FakeProbeBackend;
using test_support::kValidVideoJson;
using test_support::writeFile;

std::filesystem::path writeSample(const TemporaryDirectory &directory,
                                  std::string_view name = "clip.mp4",
                                  std::string_view bytes = "sample-bytes")
{
    const std::filesystem::path path =
        directory.path() / std::filesystem::path(std::string(name));
    writeFile(path, bytes);
    return path;
}

class BlockingBackend final : public ProbeBackend
{
public:
    explicit BlockingBackend(std::string payload = std::string(kValidVideoJson))
        : payload_(std::move(payload))
    {
    }

    [[nodiscard]] std::string_view identifier() const noexcept override
    {
        return "blocking";
    }

    [[nodiscard]] std::string version() override
    {
        return "blocking-1";
    }

    [[nodiscard]] core::errors::Result<ProbeBackendResponse, ProbeFailure>
    probe(const ProbeBackendRequest &request,
          const ProbeCancellationToken &cancellation) override
    {
        started.store(true, std::memory_order_release);

        while (!release.load(std::memory_order_acquire))
        {
            if (cancellation.isCancellationRequested())
            {
                return core::errors::Result<ProbeBackendResponse,
                                            ProbeFailure>::failure(
                    makeProbeFailure(ProbeFailureKind::Cancelled, request.path,
                                     "Probe backend was cancelled"));
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        ProbeBackendResponse response;
        response.payload = payload_;
        return core::errors::Result<ProbeBackendResponse,
                                    ProbeFailure>::success(std::move(response));
    }

    std::atomic<bool> started{false};
    std::atomic<bool> release{false};

private:
    std::string payload_;
};

bool waitFor(const std::atomic<bool> &flag,
             std::chrono::milliseconds timeout = std::chrono::seconds(5))
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;

    while (!flag.load(std::memory_order_acquire))
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    return true;
}

TEST(ProbeService, ProbesAFileAndRecordsProvenanceAndIdentity)
{
    TemporaryDirectory directory;
    const std::filesystem::path path = writeSample(directory);

    ProbeService service(std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson)));

    const ProbeResult result = service.probeOne(path);

    ASSERT_TRUE(result.succeeded()) << "probe failed";
    ASSERT_TRUE(result.media.has_value());
    EXPECT_FALSE(result.fromCache);
    EXPECT_EQ(result.media->category, MediaCategory::Video);
    EXPECT_EQ(result.media->provenance.backendIdentifier, "fake");
    EXPECT_EQ(result.media->provenance.backendVersion, "fake-1");
    ASSERT_TRUE(result.media->fileIdentity.sizeBytes.has_value());
    EXPECT_EQ(*result.media->fileIdentity.sizeBytes, 12u);
    ASSERT_TRUE(result.media->fileIdentity.canonicalPath.has_value());
}

TEST(ProbeService, ReportsMissingFileAndDirectoryInputs)
{
    TemporaryDirectory directory;
    ProbeService service(std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson)));

    const ProbeResult missing =
        service.probeOne(directory.path() / "does-not-exist.mp4");
    ASSERT_TRUE(missing.failure.has_value());
    EXPECT_EQ(missing.failure->kind, ProbeFailureKind::FileNotFound);

    const ProbeResult folder = service.probeOne(directory.path());
    ASSERT_TRUE(folder.failure.has_value());
    EXPECT_EQ(folder.failure->kind, ProbeFailureKind::InvalidRequest);
}

TEST(ProbeService, RejectsEmptyPathsAndInvalidOptions)
{
    TemporaryDirectory directory;
    const std::filesystem::path path = writeSample(directory);

    ProbeService service(std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson)));

    const ProbeResult empty = service.probeOne({});
    ASSERT_TRUE(empty.failure.has_value());
    EXPECT_EQ(empty.failure->kind, ProbeFailureKind::InvalidRequest);

    ProbeOptions options;
    options.timeout = std::chrono::milliseconds(0);

    const ProbeResult invalid = service.probeOne(path, options);
    ASSERT_TRUE(invalid.failure.has_value());
    EXPECT_EQ(invalid.failure->kind, ProbeFailureKind::InvalidRequest);
}

TEST(ProbeService, ReportsMissingBackend)
{
    TemporaryDirectory directory;
    const std::filesystem::path path = writeSample(directory);

    ProbeService service(nullptr);
    const ProbeResult result = service.probeOne(path);

    ASSERT_TRUE(result.failure.has_value());
    EXPECT_EQ(result.failure->kind,
              ProbeFailureKind::BackendInitializationFailed);
}

TEST(ProbeService, PropagatesBackendFailure)
{
    TemporaryDirectory directory;
    const std::filesystem::path path = writeSample(directory);

    auto backend = std::make_unique<FakeProbeBackend>();
    backend->handler = [](const ProbeBackendRequest &request,
                          const ProbeCancellationToken &) {
        return core::errors::Result<ProbeBackendResponse, ProbeFailure>::failure(
            makeProbeFailure(ProbeFailureKind::UnsupportedFormat, request.path,
                             "Unsupported format", "fixture"));
    };

    ProbeService service(std::move(backend));

    const ProbeResult result = service.probeOne(path);

    ASSERT_TRUE(result.failure.has_value());
    EXPECT_EQ(result.failure->kind, ProbeFailureKind::UnsupportedFormat);
    EXPECT_EQ(result.path, path);
}

TEST(ProbeService, UsesTheCacheForRepeatedProbes)
{
    TemporaryDirectory directory;
    const std::filesystem::path path = writeSample(directory);

    auto backend = std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson));
    FakeProbeBackend *raw = backend.get();

    ProbeService service(std::move(backend));

    const ProbeResult first = service.probeOne(path);
    ASSERT_TRUE(first.succeeded());
    EXPECT_FALSE(first.fromCache);
    EXPECT_EQ(raw->calls.load(), 1);

    const ProbeResult second = service.probeOne(path);
    ASSERT_TRUE(second.succeeded());
    EXPECT_TRUE(second.fromCache);
    EXPECT_EQ(raw->calls.load(), 1);
    EXPECT_EQ(service.cacheSize(), 1u);
}

TEST(ProbeService, BypassesAndInvalidatesCache)
{
    TemporaryDirectory directory;
    const std::filesystem::path path = writeSample(directory);

    auto backend = std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson));
    FakeProbeBackend *raw = backend.get();

    ProbeService service(std::move(backend));

    ProbeOptions noCache;
    noCache.useCache = false;

    ASSERT_TRUE(service.probeOne(path, noCache).succeeded());
    ASSERT_TRUE(service.probeOne(path, noCache).succeeded());
    EXPECT_EQ(raw->calls.load(), 2);
    EXPECT_EQ(service.cacheSize(), 0u);

    ASSERT_TRUE(service.probeOne(path).succeeded());
    EXPECT_EQ(raw->calls.load(), 3);

    // Replacing the file changes its size, so the next probe must not return
    // the stale cached metadata.
    writeFile(path, "a much longer replacement payload");

    const ProbeResult replaced = service.probeOne(path);
    ASSERT_TRUE(replaced.succeeded());
    EXPECT_FALSE(replaced.fromCache);
    EXPECT_EQ(raw->calls.load(), 4);
}

TEST(ProbeService, ReportsEveryFileInABatchAndProgress)
{
    TemporaryDirectory directory;
    const std::filesystem::path first = writeSample(directory, "a.mp4");
    const std::filesystem::path second = writeSample(directory, "b.mp4");

    ProbeService service(std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson)));

    std::vector<std::size_t> completed;
    const std::vector<std::filesystem::path> paths{first, second};

    const ProbeBatchResult batch = service.probeBatch(
        paths, {}, [&completed](const ProbeProgress &progress) {
            completed.push_back(progress.completed);
        });

    ASSERT_FALSE(batch.failure.has_value());
    ASSERT_EQ(batch.results.size(), 2u);
    EXPECT_TRUE(batch.succeeded());
    EXPECT_EQ(completed, (std::vector<std::size_t>{1, 2}));
}

TEST(ProbeService, RejectsBatchesAboveTheConfiguredLimit)
{
    TemporaryDirectory directory;

    ProbeService::Config config;
    config.maxBatchFiles = 2;
    ProbeService service(std::make_unique<FakeProbeBackend>(
                             std::string(kValidVideoJson)),
                         config);

    const std::vector<std::filesystem::path> paths{
        writeSample(directory, "a.mp4"), writeSample(directory, "b.mp4"),
        writeSample(directory, "c.mp4")};

    const ProbeBatchResult batch = service.probeBatch(paths);
    ASSERT_TRUE(batch.failure.has_value());
    EXPECT_EQ(batch.failure->kind, ProbeFailureKind::ResourceExhausted);

    const auto async = service.probeAsync(paths);
    ASSERT_FALSE(async);
    EXPECT_EQ(async.error().kind, ProbeFailureKind::ResourceExhausted);
}

TEST(ProbeService, RejectsTasksWhenTheQueueIsFull)
{
    TemporaryDirectory directory;
    const std::filesystem::path first = writeSample(directory, "a.mp4");
    const std::filesystem::path second = writeSample(directory, "b.mp4");
    const std::filesystem::path third = writeSample(directory, "c.mp4");

    auto backend = std::make_unique<BlockingBackend>();
    BlockingBackend *raw = backend.get();

    ProbeService::Config config;
    config.workerThreads = 1;
    config.maxQueuedTasks = 1;

    ProbeService service(std::move(backend), config);

    const auto running = service.probeAsync({first});
    ASSERT_TRUE(running);
    ASSERT_TRUE(waitFor(raw->started));

    const auto queued = service.probeAsync({second});
    ASSERT_TRUE(queued);

    const auto rejected = service.probeAsync({third});
    ASSERT_FALSE(rejected);
    EXPECT_EQ(rejected.error().kind, ProbeFailureKind::ResourceExhausted);

    raw->release.store(true, std::memory_order_release);
    EXPECT_EQ(running.value()->wait().results.size(), 1u);
    EXPECT_EQ(queued.value()->wait().results.size(), 1u);
}

TEST(ProbeService, CancelsARunningTask)
{
    TemporaryDirectory directory;
    const std::filesystem::path path = writeSample(directory);

    auto backend = std::make_unique<BlockingBackend>();
    BlockingBackend *raw = backend.get();

    ProbeService::Config config;
    config.workerThreads = 1;
    ProbeService service(std::move(backend), config);

    const auto task = service.probeAsync({path});
    ASSERT_TRUE(task);
    ASSERT_TRUE(waitFor(raw->started));

    task.value()->cancel();
    EXPECT_TRUE(task.value()->isCancellationRequested());

    const ProbeBatchResult result = task.value()->wait();
    EXPECT_TRUE(task.value()->isDone());
    ASSERT_EQ(result.results.size(), 1u);
    ASSERT_TRUE(result.results.front().failure.has_value());
    EXPECT_EQ(result.results.front().failure->kind,
              ProbeFailureKind::Cancelled);
}

TEST(ProbeService, InvokesCompletionCallback)
{
    TemporaryDirectory directory;
    const std::filesystem::path path = writeSample(directory);

    ProbeService service(std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson)));

    std::atomic<bool> completed{false};

    const auto task = service.probeAsync(
        {path}, {},
        [&completed](const ProbeBatchResult &result) {
            if (result.results.size() == 1)
            {
                completed.store(true, std::memory_order_release);
            }
        });

    ASSERT_TRUE(task);
    const ProbeBatchResult result = task.value()->wait();
    EXPECT_TRUE(result.succeeded());
    EXPECT_TRUE(waitFor(completed));
}

TEST(ProbeService, ShutdownCompletesPendingAndRunningTasks)
{
    TemporaryDirectory directory;
    const std::filesystem::path first = writeSample(directory, "a.mp4");
    const std::filesystem::path second = writeSample(directory, "b.mp4");

    std::shared_ptr<ProbeTask> running;
    std::shared_ptr<ProbeTask> queued;

    {
        auto backend = std::make_unique<BlockingBackend>();
        BlockingBackend *raw = backend.get();

        ProbeService::Config config;
        config.workerThreads = 1;
        ProbeService service(std::move(backend), config);

        running = service.probeAsync({first}).value();
        ASSERT_TRUE(waitFor(raw->started));
        queued = service.probeAsync({second}).value();
    }

    ASSERT_TRUE(running);
    ASSERT_TRUE(queued);

    const ProbeBatchResult runningResult = running->wait();
    const ProbeBatchResult queuedResult = queued->wait();

    ASSERT_EQ(runningResult.results.size(), 1u);
    ASSERT_TRUE(runningResult.results.front().failure.has_value());
    EXPECT_EQ(runningResult.results.front().failure->kind,
              ProbeFailureKind::Cancelled);

    EXPECT_TRUE(queuedResult.cancelled);
    EXPECT_TRUE(queuedResult.results.empty());
}

TEST(ProbeService, HandlesUnicodeFileNames)
{
    TemporaryDirectory directory;
    const std::filesystem::path path =
        directory.path() / std::filesystem::path(u8"caf\u00e9 clip \u65e5\u672c.mp4");
    writeFile(path, "sample-bytes");

    ProbeService service(std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson)));

    const ProbeResult result = service.probeOne(path);
    ASSERT_TRUE(result.succeeded()) << "unicode path probe failed";
    ASSERT_TRUE(result.media.has_value());
    ASSERT_TRUE(result.media->fileIdentity.canonicalPath.has_value());
}

} // namespace
} // namespace keymist::media::probe
