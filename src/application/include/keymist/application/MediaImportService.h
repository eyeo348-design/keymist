#pragma once

#include "keymist/core/errors/Result.h"
#include "keymist/core/types/Ids.h"
#include "keymist/media/MediaSource.h"
#include "keymist/media/MediaTypes.h"
#include "keymist/media/probe/ProbeOptions.h"
#include "keymist/media/probe/ProbeService.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace keymist::application
{

class ProjectSession;

// A request to import one local media file into the active project. When
// displayName is absent, the file name is used. When binId is absent, the
// project's root media bin is used.
struct ImportMediaRequest
{
    std::filesystem::path path;
    std::optional<std::string> displayName;
    std::optional<core::types::MediaBinId> binId;
};

// Values produced by probing and validated off the owning thread, ready to be
// committed to a specific project. It captures the project identity so a plan
// prepared for a project that has since closed or been replaced can never be
// committed to another project.
struct PreparedMediaImport
{
    core::types::ProjectId projectId;
    core::types::MediaId mediaId;
    core::types::MediaSourceId sourceId;
    core::types::MediaBinId binId;
    std::string displayName;
    media::MediaSource source;
};

struct ImportedMedia
{
    core::types::MediaId mediaId;
    core::types::MediaSourceId sourceId;
    core::types::MediaBinId binId;
    media::MetadataStatus metadataStatus = media::MetadataStatus::Unknown;
};

// Runs on a ProbeService worker thread. It receives the prepared result and
// must not mutate ProjectSession, ProjectDocument, or the media catalog
// directly. Post the value back to the owning thread and call commitImport()
// there.
using PreparedMediaImportCallback =
    std::function<void(core::errors::Result<PreparedMediaImport>)>;

// The outcome of importing one file within a batch. Exactly one of the status
// categories below applies; only Imported carries media identities.
enum class ImportFileResultKind : int
{
    // The file was imported successfully.
    Imported = 0,
    // The same source path was already present in the project's media catalog.
    AlreadyImported = 1,
    // The file exists but could not be probed as media (unsupported or
    // corrupt).
    Unsupported = 2,
    // The file path is invalid or does not exist.
    Invalid = 3,
    // The file could not be read due to permissions.
    PermissionDenied = 4,
    // The probe backend itself failed or was unavailable.
    ProbeFailed = 5,
    // The batch was cancelled before this file was processed.
    Cancelled = 6,
};

// The result of importing one file within a batch.
struct ImportedFileResult
{
    std::filesystem::path path;
    ImportFileResultKind kind = ImportFileResultKind::Invalid;
    // Populated only when kind is Imported.
    std::optional<core::types::MediaId> mediaId;
    std::optional<core::types::MediaSourceId> sourceId;
    // Populated when kind is not Imported; describes why the file was not
    // imported.
    std::optional<core::errors::Error> error;
};

// Policy for handling a source path that already exists in the project.
enum class DuplicateHandling : int
{
    // Skip the duplicate and report AlreadyImported.
    Skip = 0,
    // Attempt to import anyway; commitImport() will reject duplicate identities.
    Replace = 1,
};

// A request to import multiple local media files into the active project in one
// batch. When binId is absent, the project's root media bin is used for every
// file. Duplicate paths within the same request are collapsed before probing.
struct MediaImportBatchRequest
{
    std::vector<std::filesystem::path> paths;
    bool recursive = false;
    DuplicateHandling duplicateHandling = DuplicateHandling::Skip;
    std::optional<core::types::MediaBinId> binId;
};

// The aggregate result of a batch import. Individual file results describe
// every file in the request; counts are derived from them.
struct MediaImportBatchResult
{
    std::vector<ImportedFileResult> results;
    std::size_t importedCount = 0;
    std::size_t skippedCount = 0;
    std::size_t failedCount = 0;
    bool cancelled = false;
};

// Runs on a ProbeService worker thread. It receives the prepared result and
// must not mutate ProjectSession, ProjectDocument, or the media catalog
// directly. Post the value back to the owning thread and call commitImport()
// there.
using PreparedMediaImportCallback =
    std::function<void(core::errors::Result<PreparedMediaImport>)>;

// Coordinates media import across project state, probing, catalog, and library.
//
// The service owns no project or probe worker state. It borrows the session
// and the ProbeService explicitly; both outlive it in ApplicationServices or
// in the caller's composition. The flow is deliberately two-phase:
//
// 1. prepareImport()/prepareImportAsync() validates the request against the
//    active project, probes the file, and builds a validated MediaSource value.
//    It never mutates the project. The synchronous form probes on the calling
//    thread; the asynchronous form returns a ProbeTask and delivers the
//    prepared value through a worker-thread callback.
// 2. commitImport() must run on the session's owning thread. It checks that the
//    project and target bin still exist, adds the source and asset to a copy of
//    the document, and publishes the copy through ProjectSession::replaceProject().
//    Any failure leaves the project unchanged and the session's dirty state
//    untouched.
//
// A successful probe marks the imported source availability Available because
// the probe opened and read it. A failed probe returns a structured error and
// imports nothing. Partial metadata returned by a successful probe is retained
// on the source as Partial and the import still succeeds.
//
// Batch import (importMediaBatch()) processes every path independently: a
// single file failure does not invalidate other successful imports, and the
// aggregate result reports each outcome separately.
class MediaImportService final
{
public:
    MediaImportService(ProjectSession &session,
                       media::probe::ProbeService &probeService) noexcept;

    MediaImportService(const MediaImportService &) = delete;
    MediaImportService &operator=(const MediaImportService &) = delete;
    MediaImportService(MediaImportService &&) = delete;
    MediaImportService &operator=(MediaImportService &&) = delete;
    ~MediaImportService() = default;

    // Synchronous convenience: prepare on the calling thread and commit.
    [[nodiscard]] core::errors::Result<PreparedMediaImport>
    prepareImport(const ImportMediaRequest &request,
                  const media::probe::ProbeOptions &options = {});

    [[nodiscard]] core::errors::Result<ImportedMedia>
    importMedia(const ImportMediaRequest &request,
                const media::probe::ProbeOptions &options = {});

    // Validates the request and queues asynchronous probing. The returned task
    // may be waited or cancelled. The completion callback runs on a probe
    // worker thread and may be suppressed if the probe service shuts down
    // before it starts.
    [[nodiscard]] core::errors::Result<std::shared_ptr<media::probe::ProbeTask>>
    prepareImportAsync(ImportMediaRequest request,
                       PreparedMediaImportCallback completion = {},
                       const media::probe::ProbeOptions &options = {});

    // Commits a prepared import on the session's owning thread. Rejects stale
    // plans whose project changed, missing bins, duplicate identities, invalid
    // values, and candidate project states that fail validation.
    [[nodiscard]] core::errors::Result<ImportedMedia>
    commitImport(PreparedMediaImport prepared);

    // Imports every path in the batch independently. Probe failures, missing
    // files, unsupported media, and duplicates are reported per-file; one
    // failure does not invalidate another file's success. Duplicate paths within
    // the same request are collapsed before probing. Returns a structured error
    // only when the batch cannot begin at all (for example no active project or
    // empty path list).
    [[nodiscard]] core::errors::Result<MediaImportBatchResult>
    importMediaBatch(const MediaImportBatchRequest &request,
                     const media::probe::ProbeOptions &options = {});

private:
    ProjectSession &session_;
    media::probe::ProbeService &probeService_;

    // Returns true when the given source path is already present in the
    // project's media catalog (comparing against every source's current path).
    bool sourcePathAlreadyImported(const std::filesystem::path &path) const;
};

} // namespace keymist::application
