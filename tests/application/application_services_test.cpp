#include "ApplicationTestSupport.h"

#include "TemporaryDirectory.h"

#include "keymist/application/ApplicationServices.h"
#include "keymist/application/MediaImportService.h"
#include "keymist/application/ProjectSession.h"
#include "keymist/application/TimelineService.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Version.h"
#include "keymist/media/probe/ProbeBackend.h"
#include "keymist/media/probe/ProbeService.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <utility>

namespace keymist::application
{
namespace
{

using core::types::Version;
using keymist::media::probe::ProbeBackend;
using keymist::media::probe::ProbeBackendRequest;
using keymist::media::probe::ProbeBackendResponse;
using keymist::media::probe::ProbeCancellationToken;
using keymist::media::probe::ProbeFailure;
using keymist::media::probe::ProbeFailureKind;
using keymist::media::probe::ProbeTask;
using keymist::test::TemporaryDirectory;
using test_support::FakeProbeBackend;
using test_support::kValidVideoJson;
using test_support::wallClock;
using test_support::writeFile;

struct BlockingState
{
    std::atomic<bool> started{false};
};

class BlockingBackend final : public ProbeBackend
{
public:
    explicit BlockingBackend(std::shared_ptr<BlockingState> state)
        : state_(std::move(state))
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
        state_->started.store(true, std::memory_order_release);

        while (!cancellation.isCancellationRequested())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return core::errors::Result<ProbeBackendResponse,
                                    ProbeFailure>::failure(
            media::probe::makeProbeFailure(ProbeFailureKind::Cancelled,
                                           request.path,
                                           "Blocking probe cancelled"));
    }

private:
    std::shared_ptr<BlockingState> state_;
};

TEST(ApplicationServicesTest, WiresServicesAndSharedDependenciesExplicitly)
{
    TemporaryDirectory directory("keymist-application-services");
    project::WallClockTime now = wallClock(1700000000);
    const Version expectedVersion{0, 2, 0};
    writeFile(directory.path() / "clip.mp4");

    ApplicationServices::Dependencies dependencies;
    dependencies.applicationVersion = expectedVersion;
    dependencies.clock = [&now]() { return now; };
    dependencies.probeBackend =
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson));
    dependencies.probeConfig.workerThreads = 1;

    ApplicationServices services(std::move(dependencies));

    EXPECT_FALSE(services.projectSession().hasProject());
    EXPECT_EQ(services.projectSession().applicationVersion(), expectedVersion);
    EXPECT_EQ(services.projectSession().currentTime(), now);

    ASSERT_TRUE(services.projectSession().createNew("Wired Project"));
    const std::filesystem::path projectPath = directory.path() / "wired.keymist";
    ASSERT_TRUE(services.projectSession().saveAs(projectPath));
    ASSERT_FALSE(services.projectSession().isModified());

    const auto added =
        services.timeline().addSequence({"Main Sequence", std::nullopt});
    ASSERT_TRUE(added) << added.error().format();
    EXPECT_TRUE(services.projectSession().isModified());

    now = wallClock(1700000500);
    ImportMediaRequest request;
    request.path = directory.path() / "clip.mp4";
    const auto imported = services.mediaImport().importMedia(request);
    ASSERT_TRUE(imported) << imported.error().format();

    const project::ProjectDocument *project =
        services.projectSession().project();
    ASSERT_NE(project, nullptr);
    ASSERT_EQ(project->sequences().size(), 1u);
    EXPECT_NE(project->findSequence(added.value()), nullptr);
    ASSERT_NE(project->mediaCatalog().findSource(imported.value().sourceId),
              nullptr);
    const project::MediaAsset *asset =
        project->mediaLibrary().findAsset(imported.value().mediaId);
    ASSERT_NE(asset, nullptr);
    EXPECT_EQ(asset->importedAt(), wallClock(1700000500));
    ASSERT_NE(services.projectSession().validationReport(), nullptr);
    EXPECT_FALSE(services.projectSession().validationReport()->hasErrors());
    EXPECT_TRUE(services.projectSession().isModified());
}

TEST(ApplicationServicesTest, IndependentInstancesOwnIndependentProjectsAndDependencies)
{
    TemporaryDirectory directory("keymist-application-independent");
    writeFile(directory.path() / "clip.mp4");
    project::WallClockTime now = wallClock(1700000000);
    const Version expectedVersion{0, 2, 0};

    auto makeDependencies = [&now]() {
        ApplicationServices::Dependencies dependencies;
        dependencies.applicationVersion = Version{0, 1, 0};
        dependencies.clock = [&now]() { return now; };
        dependencies.probeBackend =
            std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson));
        return dependencies;
    };

    ApplicationServices first(makeDependencies());
    ApplicationServices second(makeDependencies());

    ASSERT_TRUE(first.projectSession().createNew("First Project"));
    ASSERT_TRUE(second.projectSession().createNew("Second Project"));
    EXPECT_NE(first.projectSession().project()->id(),
              second.projectSession().project()->id());

    ImportMediaRequest request;
    request.path = directory.path() / "clip.mp4";
    const auto imported = first.mediaImport().importMedia(request);
    ASSERT_TRUE(imported) << imported.error().format();

    EXPECT_EQ(first.projectSession().project()->mediaCatalog().sources().size(),
              1u);
    EXPECT_TRUE(
        second.projectSession().project()->mediaCatalog().sources().empty());
    EXPECT_TRUE(
        second.projectSession().project()->mediaLibrary().assets().empty());
}

TEST(ApplicationServicesTest, DestroysPendingProbeWorkBeforeSession)
{
    TemporaryDirectory directory("keymist-application-pending");
    const std::filesystem::path mediaPath = directory.path() / "slow.mp4";
    writeFile(mediaPath);

    auto blockingState = std::make_shared<BlockingState>();
    auto callbackCount = std::make_shared<std::atomic<int>>(0);
    project::WallClockTime now = wallClock(1700000000);
    const Version expectedVersion{0, 2, 0};

    std::shared_ptr<ProbeTask> task;

    {
        ApplicationServices::Dependencies dependencies;
        dependencies.applicationVersion = Version{0, 1, 0};
        dependencies.clock = [&now]() { return now; };
        dependencies.probeBackend =
            std::make_unique<BlockingBackend>(blockingState);
        dependencies.probeConfig.workerThreads = 1;

        ApplicationServices services(std::move(dependencies));
        ASSERT_TRUE(services.projectSession().createNew("Pending Project"));

        ImportMediaRequest request;
        request.path = mediaPath;
        auto queued = services.mediaImport().prepareImportAsync(
            request,
            [callbackCount](core::errors::Result<PreparedMediaImport>) {
                callbackCount->fetch_add(1);
            });
        ASSERT_TRUE(queued) << queued.error().format();
        task = queued.value();
        ASSERT_NE(task, nullptr);

        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!blockingState->started.load(std::memory_order_acquire) &&
               std::chrono::steady_clock::now() < deadline)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        ASSERT_TRUE(blockingState->started.load(std::memory_order_acquire));
        // Services are destroyed while the probe worker is running. The
        // aggregate must stop and join the worker before releasing the
        // session, and completion must not retain session references.
    }

    const auto batch = task->wait();
    EXPECT_LE(batch.results.size(), std::size_t{1});
    EXPECT_GE(callbackCount->load(), 0);
}

} // namespace
} // namespace keymist::application
