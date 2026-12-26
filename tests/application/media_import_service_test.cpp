#include "ApplicationTestSupport.h"

#include "TemporaryDirectory.h"

#include "keymist/application/MediaImportService.h"
#include "keymist/application/ProjectSession.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/media/probe/ProbeService.h"
#include "keymist/project/MediaAsset.h"
#include "keymist/project/MediaLibrary.h"
#include "keymist/project_io/ProjectFile.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>

namespace keymist::application
{
namespace
{

using core::errors::ErrorCode;
using core::types::Version;
using keymist::media::MetadataStatus;
using keymist::media::probe::ProbeBackend;
using keymist::media::probe::ProbeBackendRequest;
using keymist::media::probe::ProbeBackendResponse;
using keymist::media::probe::ProbeBatchResult;
using keymist::media::probe::ProbeCancellationToken;
using keymist::media::probe::ProbeFailure;
using keymist::media::probe::ProbeFailureKind;
using keymist::media::probe::ProbeService;
using keymist::media::probe::ProbeTask;
using keymist::test::TemporaryDirectory;
using test_support::FakeProbeBackend;
using test_support::kMalformedJson;
using test_support::kMissingStreamsJson;
using test_support::kNoStreamsJson;
using test_support::kPartialVideoJson;
using test_support::kValidVideoJson;
using test_support::wallClock;
using test_support::writeFile;

struct AsyncState
{
    std::mutex mutex;
    std::condition_variable condition;
    bool done = false;
    std::thread::id callbackThread;
    std::optional<core::errors::Result<PreparedMediaImport>> result;
};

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

class MediaImportServiceTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        now_ = wallClock(1700000000);
        session_ = std::make_unique<ProjectSession>(
            Version{0, 1, 0}, [this]() { return now_; });
        ASSERT_TRUE(session_->createNew("Import Project"));
        ASSERT_TRUE(session_->saveAs(projectPath()));
        ASSERT_FALSE(session_->isModified());
    }

    [[nodiscard]] std::filesystem::path projectPath() const
    {
        return directory_.path() / "import.keymist";
    }

    [[nodiscard]] std::filesystem::path makeMediaFile(
        std::string name = "clip.mp4", std::string_view bytes = "media-bytes")
    {
        const std::filesystem::path path = directory_.path() / name;
        writeFile(path, bytes);
        return path;
    }

    TemporaryDirectory directory_{"keymist-application-import"};
    project::WallClockTime now_;
    std::unique_ptr<ProjectSession> session_;
};

TEST_F(MediaImportServiceTest, ImportsMediaAndCommitsSourceAndAsset)
{
    const std::filesystem::path mediaPath = makeMediaFile();
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    const project::ProjectDocument *before = session_->project();
    ASSERT_NE(before, nullptr);
    const core::types::ProjectId projectId = before->id();
    const core::types::MediaBinId rootBinId = before->mediaLibrary().rootBinId();

    ImportMediaRequest request;
    request.path = mediaPath;

    auto preparedResult = importService.prepareImport(request);
    ASSERT_TRUE(preparedResult) << preparedResult.error().format();
    PreparedMediaImport prepared = std::move(preparedResult).value();

    // Preparation validates and probes without mutating the project or its
    // dirty state.
    EXPECT_FALSE(session_->isModified());
    EXPECT_TRUE(session_->project()->mediaCatalog().sources().empty());
    EXPECT_TRUE(session_->project()->mediaLibrary().assets().empty());

    EXPECT_EQ(prepared.projectId, projectId);
    EXPECT_TRUE(prepared.mediaId.isValid());
    EXPECT_TRUE(prepared.sourceId.isValid());
    EXPECT_EQ(prepared.binId, rootBinId);
    EXPECT_EQ(prepared.displayName, "clip.mp4");
    ASSERT_TRUE(prepared.source.isValid());
    EXPECT_EQ(prepared.source.id(), prepared.sourceId);
    EXPECT_EQ(prepared.source.originalFileName(), "clip.mp4");
    EXPECT_EQ(prepared.source.sourceType(),
              media::MediaSourceType::LocalFile);
    EXPECT_EQ(prepared.source.category(), media::MediaCategory::Video);
    EXPECT_EQ(prepared.source.status(), MetadataStatus::Detected);
    ASSERT_TRUE(prepared.source.format().has_value());
    EXPECT_EQ(prepared.source.format()->identifier(),
              "mov,mp4,m4a,3gp,3g2,mj2");
    ASSERT_TRUE(prepared.source.duration().has_value());
    EXPECT_EQ(prepared.source.duration()->ticks(), 2402400);
    EXPECT_EQ(prepared.source.streamCount(), 1u);
    EXPECT_EQ(prepared.source.location().originalPath(), mediaPath);
    EXPECT_EQ(prepared.source.location().currentPath(), mediaPath);
    EXPECT_EQ(prepared.source.location().availability(),
              media::MediaAvailability::Available);

    const core::types::MediaId mediaId = prepared.mediaId;
    const core::types::MediaSourceId sourceId = prepared.sourceId;
    const auto expectedSource = prepared.source;

    now_ = wallClock(1700000400);
    const auto committed = importService.commitImport(std::move(prepared));
    ASSERT_TRUE(committed) << committed.error().format();
    const ImportedMedia &imported = committed.value();

    EXPECT_EQ(imported.mediaId, mediaId);
    EXPECT_EQ(imported.sourceId, sourceId);
    EXPECT_EQ(imported.binId, rootBinId);
    EXPECT_EQ(imported.metadataStatus, MetadataStatus::Detected);
    EXPECT_TRUE(session_->isModified());

    const project::ProjectDocument *project = session_->project();
    ASSERT_NE(project, nullptr);
    const media::MediaSource *source =
        project->mediaCatalog().findSource(sourceId);
    ASSERT_NE(source, nullptr);
    EXPECT_EQ(*source, expectedSource);

    const project::MediaAsset *asset =
        project->mediaLibrary().findAsset(mediaId);
    ASSERT_NE(asset, nullptr);
    EXPECT_EQ(asset->sourceId(), sourceId);
    EXPECT_EQ(asset->binId(), rootBinId);
    EXPECT_EQ(asset->displayName(), "clip.mp4");
    EXPECT_EQ(asset->importedAt(), wallClock(1700000400));
    ASSERT_NE(session_->validationReport(), nullptr);
    EXPECT_FALSE(session_->validationReport()->hasErrors());
    EXPECT_FALSE(session_->validate().hasErrors());

    const std::filesystem::path savedPath = directory_.path() / "roundtrip.keymist";
    ASSERT_TRUE(session_->saveAs(savedPath));
    const auto loaded = project_io::loadProject(savedPath);
    ASSERT_TRUE(loaded) << loaded.error().format();
    EXPECT_EQ(loaded.value().document, *session_->project());
    EXPECT_FALSE(loaded.value().validation.hasErrors());
}

TEST_F(MediaImportServiceTest, UsesExplicitDisplayNameAndTargetBin)
{
    const auto nestedBin = [&]() {
        project::ProjectDocument candidate = *session_->project();
        const auto added = candidate.mediaLibrary().addBin(
            "Interviews", candidate.mediaLibrary().rootBinId());
        EXPECT_TRUE(added);
        const auto binId = added.valueOr(core::types::MediaBinId{});
        EXPECT_TRUE(session_->replaceProject(std::move(candidate)));
        return binId;
    }();

    const std::filesystem::path mediaPath = makeMediaFile("take.mov");
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    ImportMediaRequest request;
    request.path = mediaPath;
    request.displayName = "Interview Clip";
    request.binId = nestedBin;

    const auto imported = importService.importMedia(request);
    ASSERT_TRUE(imported) << imported.error().format();
    EXPECT_EQ(imported.value().binId, nestedBin);
    EXPECT_EQ(imported.value().metadataStatus, MetadataStatus::Detected);

    const project::ProjectDocument *project = session_->project();
    const project::MediaAsset *asset =
        project->mediaLibrary().findAsset(imported.value().mediaId);
    ASSERT_NE(asset, nullptr);
    EXPECT_EQ(asset->displayName(), "Interview Clip");
    EXPECT_EQ(asset->binId(), nestedBin);
    const media::MediaSource *source =
        project->mediaCatalog().findSource(imported.value().sourceId);
    ASSERT_NE(source, nullptr);
    EXPECT_EQ(source->originalFileName(), "take.mov");
    EXPECT_EQ(source->location().currentPath(), mediaPath);
}

TEST_F(MediaImportServiceTest, RejectsInvalidRequestsWithoutProbing)
{
    auto backend = std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson));
    FakeProbeBackend *backendPtr = backend.get();
    ProbeService probeService(std::move(backend));
    MediaImportService importService(*session_, probeService);

    const std::filesystem::path validPath = makeMediaFile();
    const project::ProjectDocument before = *session_->project();

    ImportMediaRequest request;
    request.path = std::filesystem::path{};
    auto emptyPath = importService.prepareImport(request);
    ASSERT_FALSE(emptyPath);
    EXPECT_EQ(emptyPath.error().code(), ErrorCode::InvalidArgument);

    request.path = validPath;
    request.displayName = "";
    auto emptyDisplayName = importService.prepareImport(request);
    ASSERT_FALSE(emptyDisplayName);
    EXPECT_EQ(emptyDisplayName.error().code(), ErrorCode::InvalidArgument);

    request.displayName = std::string(201, 'a');
    auto longDisplayName = importService.prepareImport(request);
    ASSERT_FALSE(longDisplayName);
    EXPECT_EQ(longDisplayName.error().code(), ErrorCode::InvalidArgument);

    request.displayName = std::string("bad\nname");
    auto controlDisplayName = importService.prepareImport(request);
    ASSERT_FALSE(controlDisplayName);
    EXPECT_EQ(controlDisplayName.error().code(), ErrorCode::InvalidArgument);

    request.displayName.reset();
    const auto missingBin = core::types::MediaBinId::generate();
    ASSERT_TRUE(missingBin);
    request.binId = missingBin.value();
    auto unknownBin = importService.prepareImport(request);
    ASSERT_FALSE(unknownBin);
    EXPECT_EQ(unknownBin.error().code(), ErrorCode::InvalidArgument);

    request.binId.reset();
    request.path = directory_.path() / "bad\nname.mp4";
    auto invalidFileName = importService.prepareImport(request);
    ASSERT_FALSE(invalidFileName);
    EXPECT_EQ(invalidFileName.error().code(), ErrorCode::InvalidArgument);

    EXPECT_EQ(backendPtr->calls.load(), 0);
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(*session_->project(), before);

    // Without an active project, media import is unavailable.
    ProjectSession emptySession(Version{0, 1, 0},
                                [this]() { return now_; });
    MediaImportService unavailableService(emptySession, probeService);
    ImportMediaRequest validRequest;
    validRequest.path = validPath;
    auto noProject = unavailableService.prepareImport(validRequest);
    ASSERT_FALSE(noProject);
    EXPECT_EQ(noProject.error().code(), ErrorCode::ResourceUnavailable);

    auto asyncNoProject =
        unavailableService.prepareImportAsync(validRequest);
    ASSERT_FALSE(asyncNoProject);
    EXPECT_EQ(asyncNoProject.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_EQ(backendPtr->calls.load(), 0);
}

TEST_F(MediaImportServiceTest, ProbeAndMetadataFailuresLeaveProjectUnchanged)
{
    const std::filesystem::path mediaPath = makeMediaFile();
    const project::ProjectDocument before = *session_->project();

    {
        ProbeService probeService(
            std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
        MediaImportService importService(*session_, probeService);

        ImportMediaRequest missingRequest;
        missingRequest.path = directory_.path() / "missing.mp4";
        const auto missing = importService.importMedia(missingRequest);
        ASSERT_FALSE(missing);
        EXPECT_EQ(missing.error().code(), ErrorCode::FileNotFound);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    }

    {
        auto backend = std::make_unique<FakeProbeBackend>();
        backend->handler = [](const ProbeBackendRequest &request,
                              const ProbeCancellationToken &) {
            return core::errors::Result<ProbeBackendResponse,
                                        ProbeFailure>::failure(
                media::probe::makeProbeFailure(
                    ProbeFailureKind::BackendFailure, request.path,
                    "Backend reported a failure"));
        };
        ProbeService probeService(std::move(backend));
        MediaImportService importService(*session_, probeService);

        ImportMediaRequest request;
        request.path = mediaPath;
        const auto failed = importService.importMedia(request);
        ASSERT_FALSE(failed);
        EXPECT_EQ(failed.error().code(), ErrorCode::MediaProbeBackendFailure);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    }

    const auto expectBackendFailure = [&](std::string_view payload,
                                          ErrorCode expectedCode) {
        ProbeService probeService(
            std::make_unique<FakeProbeBackend>(std::string(payload)));
        MediaImportService importService(*session_, probeService);

        ImportMediaRequest request;
        request.path = mediaPath;
        const auto result = importService.importMedia(request);
        ASSERT_FALSE(result) << "payload unexpectedly succeeded: "
                             << payload;
        EXPECT_EQ(result.error().code(), expectedCode);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    };

    expectBackendFailure(kMalformedJson, ErrorCode::MediaProbeInvalidOutput);
    expectBackendFailure(kMissingStreamsJson,
                         ErrorCode::MediaProbeMissingMetadata);
    expectBackendFailure(kNoStreamsJson, ErrorCode::MediaProbeNoStreams);
}

TEST_F(MediaImportServiceTest, PartialMetadataSucceedsAndRecordsPartialStatus)
{
    const std::filesystem::path mediaPath = makeMediaFile();
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kPartialVideoJson)));
    MediaImportService importService(*session_, probeService);

    ImportMediaRequest request;
    request.path = mediaPath;
    const auto imported = importService.importMedia(request);
    ASSERT_TRUE(imported) << imported.error().format();
    EXPECT_EQ(imported.value().metadataStatus, MetadataStatus::Partial);

    const project::ProjectDocument *project = session_->project();
    const media::MediaSource *source =
        project->mediaCatalog().findSource(imported.value().sourceId);
    ASSERT_NE(source, nullptr);
    EXPECT_EQ(source->status(), MetadataStatus::Partial);
    EXPECT_EQ(source->category(), media::MediaCategory::Video);
    EXPECT_TRUE(project->mediaLibrary().findAsset(imported.value().mediaId) !=
                nullptr);
    ASSERT_NE(session_->validationReport(), nullptr);
    EXPECT_FALSE(session_->validationReport()->hasErrors());
}

TEST_F(MediaImportServiceTest, AsynchronousPreparationRunsOffThreadAndCommitsOnOwner)
{
    const std::filesystem::path mediaPath = makeMediaFile();
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    auto state = std::make_shared<AsyncState>();
    const std::thread::id ownerThread = std::this_thread::get_id();

    ImportMediaRequest request;
    request.path = mediaPath;

    const auto queued = importService.prepareImportAsync(
        request,
        [state](core::errors::Result<PreparedMediaImport> result) {
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->callbackThread = std::this_thread::get_id();
                state->result.emplace(std::move(result));
                state->done = true;
            }
            state->condition.notify_all();
        });
    ASSERT_TRUE(queued) << queued.error().format();
    const std::shared_ptr<ProbeTask> task = queued.value();
    ASSERT_NE(task, nullptr);

    {
        std::unique_lock<std::mutex> lock(state->mutex);
        ASSERT_TRUE(state->condition.wait_for(
            lock, std::chrono::seconds(10),
            [&state]() { return state->done; }));
    }

    const auto batch = task->wait();
    EXPECT_EQ(batch.results.size(), 1u);
    ASSERT_TRUE(state->result.has_value());
    EXPECT_NE(state->callbackThread, ownerThread);
    ASSERT_TRUE(*state->result) << state->result->error().format();
    PreparedMediaImport prepared = std::move(*state->result).value();

    // The worker callback produced a value only. The project remains clean
    // until the owner thread commits the plan.
    EXPECT_FALSE(session_->isModified());
    EXPECT_TRUE(session_->project()->mediaCatalog().sources().empty());
    EXPECT_TRUE(session_->project()->mediaLibrary().assets().empty());

    now_ = wallClock(1700000600);
    const auto committed = importService.commitImport(std::move(prepared));
    ASSERT_TRUE(committed) << committed.error().format();
    EXPECT_TRUE(session_->isModified());

    const project::MediaAsset *asset =
        session_->project()->mediaLibrary().findAsset(committed.value().mediaId);
    ASSERT_NE(asset, nullptr);
    EXPECT_EQ(asset->importedAt(), wallClock(1700000600));
}

TEST_F(MediaImportServiceTest, AsynchronousInvalidRequestAndCancellationDoNotMutateProject)
{
    const std::filesystem::path mediaPath = makeMediaFile();
    auto backend = std::make_unique<FakeProbeBackend>(
        std::string(kValidVideoJson));
    FakeProbeBackend *backendPtr = backend.get();
    ProbeService validProbe(std::move(backend));
    MediaImportService validImport(*session_, validProbe);

    std::atomic<int> unexpectedCallbacks{0};
    ImportMediaRequest invalidRequest;
    invalidRequest.path = std::filesystem::path{};
    const auto rejected = validImport.prepareImportAsync(
        invalidRequest, [&unexpectedCallbacks](auto) {
            ++unexpectedCallbacks;
        });
    ASSERT_FALSE(rejected);
    EXPECT_EQ(rejected.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(backendPtr->calls.load(), 0);
    EXPECT_EQ(unexpectedCallbacks.load(), 0);

    // Cancellation of a queued probe is reported as OperationCancelled and does
    // not change the project.
    auto blockingState = std::make_shared<BlockingState>();
    ProbeService blockingProbe(
        std::make_unique<BlockingBackend>(blockingState));
    MediaImportService blockingImport(*session_, blockingProbe);

    auto state = std::make_shared<AsyncState>();
    ImportMediaRequest request;
    request.path = mediaPath;
    const auto queued = blockingImport.prepareImportAsync(
        request,
        [state](core::errors::Result<PreparedMediaImport> result) {
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->result.emplace(std::move(result));
                state->done = true;
            }
            state->condition.notify_all();
        });
    ASSERT_TRUE(queued) << queued.error().format();
    const std::shared_ptr<ProbeTask> task = queued.value();

    const auto startedDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!blockingState->started.load(std::memory_order_acquire) &&
           std::chrono::steady_clock::now() < startedDeadline)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    ASSERT_TRUE(blockingState->started.load(std::memory_order_acquire));

    task->cancel();

    {
        std::unique_lock<std::mutex> lock(state->mutex);
        ASSERT_TRUE(state->condition.wait_for(
            lock, std::chrono::seconds(10),
            [&state]() { return state->done; }));
    }

    ASSERT_TRUE(state->result.has_value());
    ASSERT_FALSE(*state->result);
    EXPECT_EQ(state->result->error().code(), ErrorCode::OperationCancelled);
    EXPECT_FALSE(session_->isModified());
    EXPECT_TRUE(session_->project()->mediaCatalog().sources().empty());
}

TEST_F(MediaImportServiceTest, CommitRejectsTamperedAndDuplicatePlans)
{
    const std::filesystem::path mediaPath = makeMediaFile();
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    ImportMediaRequest request;
    request.path = mediaPath;
    auto preparedResult = importService.prepareImport(request);
    ASSERT_TRUE(preparedResult);
    const PreparedMediaImport prepared = preparedResult.value();
    const project::ProjectDocument before = *session_->project();

    {
        PreparedMediaImport tampered = prepared;
        tampered.mediaId = {};
        const auto result = importService.commitImport(std::move(tampered));
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    }

    {
        PreparedMediaImport tampered = prepared;
        tampered.sourceId = {};
        const auto result = importService.commitImport(std::move(tampered));
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    }

    {
        PreparedMediaImport tampered = prepared;
        tampered.binId = {};
        const auto result = importService.commitImport(std::move(tampered));
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    }

    {
        PreparedMediaImport tampered = prepared;
        tampered.displayName = "";
        const auto result = importService.commitImport(std::move(tampered));
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    }

    {
        PreparedMediaImport tampered = prepared;
        tampered.source = {};
        const auto result = importService.commitImport(std::move(tampered));
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    }

    {
        PreparedMediaImport tampered = prepared;
        const auto otherId = core::types::MediaSourceId::generate();
        ASSERT_TRUE(otherId);
        tampered.sourceId = otherId.value();
        const auto result = importService.commitImport(std::move(tampered));
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
        EXPECT_FALSE(session_->isModified());
        EXPECT_EQ(*session_->project(), before);
    }

    const auto committed = importService.commitImport(prepared);
    ASSERT_TRUE(committed) << committed.error().format();
    EXPECT_TRUE(session_->isModified());
    const project::ProjectDocument afterCommit = *session_->project();

    const auto duplicate = importService.commitImport(prepared);
    ASSERT_FALSE(duplicate);
    EXPECT_EQ(duplicate.error().code(), ErrorCode::DuplicateMediaSource);
    EXPECT_TRUE(session_->isModified());
    EXPECT_EQ(*session_->project(), afterCommit);
}

TEST_F(MediaImportServiceTest, CommitRejectsStalePlanAfterProjectLifecycleChange)
{
    const std::filesystem::path mediaPath = makeMediaFile();
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    ImportMediaRequest request;
    request.path = mediaPath;
    auto preparedResult = importService.prepareImport(request);
    ASSERT_TRUE(preparedResult);
    const PreparedMediaImport prepared = preparedResult.value();

    ASSERT_TRUE(session_->close(true));
    const auto noProject = importService.commitImport(prepared);
    ASSERT_FALSE(noProject);
    EXPECT_EQ(noProject.error().code(), ErrorCode::ResourceUnavailable);

    ASSERT_TRUE(session_->createNew("Different Project"));
    const auto differentProject = importService.commitImport(prepared);
    ASSERT_FALSE(differentProject);
    EXPECT_EQ(differentProject.error().code(), ErrorCode::OperationCancelled);
    EXPECT_TRUE(session_->project()->mediaCatalog().sources().empty());
    EXPECT_TRUE(session_->project()->mediaLibrary().assets().empty());
}

TEST_F(MediaImportServiceTest, CommitRejectsPlanWhoseTargetBinWasRemoved)
{
    project::ProjectDocument withBin = *session_->project();
    const auto nestedBin = withBin.mediaLibrary().addBin(
        "Temporary Bin", withBin.mediaLibrary().rootBinId());
    ASSERT_TRUE(nestedBin);
    const core::types::MediaBinId binId = nestedBin.value();
    ASSERT_TRUE(session_->replaceProject(std::move(withBin)));
    ASSERT_TRUE(session_->save());

    const std::filesystem::path mediaPath = makeMediaFile();
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    ImportMediaRequest request;
    request.path = mediaPath;
    request.binId = binId;
    auto prepared = importService.prepareImport(request);
    ASSERT_TRUE(prepared);

    project::ProjectDocument withoutBin = *session_->project();
    ASSERT_TRUE(withoutBin.mediaLibrary().removeBin(binId));
    ASSERT_TRUE(session_->replaceProject(std::move(withoutBin)));
    ASSERT_TRUE(session_->save());
    const project::ProjectDocument before = *session_->project();
    ASSERT_FALSE(session_->isModified());

    const auto staleBin = importService.commitImport(std::move(prepared).value());
    ASSERT_FALSE(staleBin);
    EXPECT_EQ(staleBin.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_FALSE(session_->isModified());
}

TEST_F(MediaImportServiceTest, BatchImportsMultipleValidFiles)
{
    const std::filesystem::path path1 = makeMediaFile("clip1.mp4");
    const std::filesystem::path path2 = makeMediaFile("clip2.mp4");
    const std::filesystem::path path3 = makeMediaFile("clip3.mov");

    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    MediaImportBatchRequest request;
    request.paths = {path1, path2, path3};

    const auto result = importService.importMediaBatch(request);
    ASSERT_TRUE(result) << result.error().format();

    const MediaImportBatchResult &batch = result.value();
    EXPECT_EQ(batch.importedCount, 3u);
    EXPECT_EQ(batch.skippedCount, 0u);
    EXPECT_EQ(batch.failedCount, 0u);
    EXPECT_FALSE(batch.cancelled);
    ASSERT_EQ(batch.results.size(), 3u);

    for (const ImportedFileResult &fileResult : batch.results)
    {
        EXPECT_EQ(fileResult.kind, ImportFileResultKind::Imported);
        ASSERT_TRUE(fileResult.mediaId.has_value());
        ASSERT_TRUE(fileResult.sourceId.has_value());
    }

    // All three assets should be in the project.
    const project::ProjectDocument *project = session_->project();
    ASSERT_NE(project, nullptr);
    EXPECT_EQ(project->mediaLibrary().assets().size(), 3u);
    EXPECT_EQ(project->mediaCatalog().sources().size(), 3u);
}

TEST_F(MediaImportServiceTest, BatchReportsPartialSuccess)
{
    const std::filesystem::path validPath = makeMediaFile("good.mp4");
    const std::filesystem::path missingPath =
        directory_.path() / "does-not-exist.mp4";
    const std::filesystem::path invalidPath = directory_.path() / "bad";

    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    MediaImportBatchRequest request;
    request.paths = {validPath, missingPath, invalidPath};

    const auto result = importService.importMediaBatch(request);
    ASSERT_TRUE(result) << result.error().format();

    const MediaImportBatchResult &batch = result.value();
    EXPECT_EQ(batch.importedCount, 1u);
    EXPECT_EQ(batch.failedCount, 2u);
    EXPECT_EQ(batch.skippedCount, 0u);
    ASSERT_EQ(batch.results.size(), 3u);

    // First result: imported.
    ASSERT_EQ(batch.results[0].kind, ImportFileResultKind::Imported);
    EXPECT_EQ(batch.results[0].path, validPath);

    // Second result: invalid (missing file).
    ASSERT_EQ(batch.results[1].kind, ImportFileResultKind::Invalid);
    EXPECT_EQ(batch.results[1].path, missingPath);

    // Third result: invalid (not a regular file / doesn't exist).
    ASSERT_EQ(batch.results[2].kind, ImportFileResultKind::Invalid);
    EXPECT_EQ(batch.results[2].path, invalidPath);

    // Only one asset should be in the project.
    const project::ProjectDocument *project = session_->project();
    ASSERT_NE(project, nullptr);
    EXPECT_EQ(project->mediaLibrary().assets().size(), 1u);
    EXPECT_EQ(project->mediaCatalog().sources().size(), 1u);
}

TEST_F(MediaImportServiceTest, BatchCollapsesDuplicatePathsWithinRequest)
{
    const std::filesystem::path path = makeMediaFile("duplicate.mp4");

    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    MediaImportBatchRequest request;
    request.paths = {path, path, path};

    const auto result = importService.importMediaBatch(request);
    ASSERT_TRUE(result) << result.error().format();

    const MediaImportBatchResult &batch = result.value();
    // Duplicate paths within the same request are collapsed before probing,
    // so only one probe/commit happens.
    EXPECT_EQ(batch.importedCount, 1u);
    EXPECT_EQ(batch.failedCount, 0u);
    ASSERT_EQ(batch.results.size(), 1u);
    EXPECT_EQ(batch.results[0].kind, ImportFileResultKind::Imported);
}

TEST_F(MediaImportServiceTest, BatchSkipsAlreadyImportedSource)
{
    const std::filesystem::path path = makeMediaFile("already.mp4");

    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    // Import once first.
    ImportMediaRequest firstRequest;
    firstRequest.path = path;
    const auto first = importService.importMedia(firstRequest);
    ASSERT_TRUE(first);

    // Now import the same path again in a batch.
    MediaImportBatchRequest batchRequest;
    batchRequest.paths = {path};
    batchRequest.duplicateHandling = DuplicateHandling::Skip;

    const auto result = importService.importMediaBatch(batchRequest);
    ASSERT_TRUE(result) << result.error().format();

    const MediaImportBatchResult &batch = result.value();
    EXPECT_EQ(batch.importedCount, 0u);
    EXPECT_EQ(batch.skippedCount, 1u);
    EXPECT_EQ(batch.failedCount, 0u);
    ASSERT_EQ(batch.results.size(), 1u);
    EXPECT_EQ(batch.results[0].kind, ImportFileResultKind::AlreadyImported);

    // Project should still have only one asset.
    const project::ProjectDocument *project = session_->project();
    ASSERT_NE(project, nullptr);
    EXPECT_EQ(project->mediaLibrary().assets().size(), 1u);
}

TEST_F(MediaImportServiceTest, BatchRejectsEmptyRequest)
{
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService importService(*session_, probeService);

    MediaImportBatchRequest request;
    const auto result = importService.importMediaBatch(request);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
}

TEST_F(MediaImportServiceTest, BatchRejectsWithoutActiveProject)
{
    ProjectSession emptySession(Version{0, 1, 0}, [this]() { return now_; });
    ProbeService probeService(
        std::make_unique<FakeProbeBackend>(std::string(kValidVideoJson)));
    MediaImportService unavailableService(emptySession, probeService);

    MediaImportBatchRequest request;
    request.paths = {makeMediaFile()};
    const auto result = unavailableService.importMediaBatch(request);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::ResourceUnavailable);
}

} // namespace
} // namespace keymist::application
