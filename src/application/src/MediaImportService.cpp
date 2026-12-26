#include "keymist/application/MediaImportService.h"

#include "ApplicationError.h"
#include "keymist/application/ProjectSession.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/media/MediaLocation.h"
#include "keymist/media/probe/ProbedMedia.h"
#include "keymist/project/MediaAsset.h"
#include "keymist/project/ProjectTypes.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace keymist::application
{

namespace
{

struct ImportContext
{
    core::types::ProjectId projectId;
    core::types::MediaId mediaId;
    core::types::MediaSourceId sourceId;
    core::types::MediaBinId binId;
    std::string displayName;
    std::filesystem::path path;
    std::string originalFileName;
};

std::string pathToUtf8(const std::filesystem::path &path)
{
    const std::u8string value = path.u8string();
    return std::string(reinterpret_cast<const char *>(value.data()),
                       value.size());
}

core::errors::Error probeFailureError(
    const media::probe::ProbeFailure &failure, std::string context)
{
    if (failure.error.has_value())
    {
        return failure.error->withContext(context);
    }

    return media::probe::makeProbeError(
               failure.kind, "Media probe failed",
               "the probe returned no error diagnostic")
        .withContext(std::move(context));
}

core::errors::Result<std::string>
resolveDisplayName(const ImportMediaRequest &request)
{
    if (request.displayName.has_value())
    {
        const auto valid =
            project::validateObjectName(*request.displayName, "media asset");

        if (!valid)
        {
            return core::errors::Result<std::string>::failure(
                valid.error().withContext("validating media import"));
        }

        return core::errors::Result<std::string>::success(
            *request.displayName);
    }

    const std::string derived = pathToUtf8(request.path.filename());
    const auto valid = project::validateObjectName(derived, "media asset");

    if (!valid)
    {
        return core::errors::Result<std::string>::failure(
            valid.error().withContext("deriving media import display name"));
    }

    return core::errors::Result<std::string>::success(derived);
}

core::errors::Result<ImportContext>
makeImportContext(ProjectSession &session, const ImportMediaRequest &request)
{
    const project::ProjectDocument *project = session.project();

    if (project == nullptr)
    {
        return core::errors::Result<ImportContext>::failure(
            detail::applicationError(
                core::errors::ErrorCode::ResourceUnavailable,
                "No active project",
                "media can only be imported while a project is open")
                .withContext("preparing media import"));
    }

    if (request.path.empty())
    {
        return core::errors::Result<ImportContext>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid media import request",
                "the media path is empty")
                .withContext("preparing media import"));
    }

    const std::string originalFileName = pathToUtf8(request.path.filename());

    if (!media::isValidMetadataText(originalFileName))
    {
        return core::errors::Result<ImportContext>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid media file name",
                "the media filename must be non-empty, at most 512 UTF-8 "
                "bytes, and contain no control characters")
                .withContext("validating media import"));
    }

    auto displayName = resolveDisplayName(request);

    if (!displayName)
    {
        return core::errors::Result<ImportContext>::failure(
            displayName.error());
    }

    const project::MediaLibrary &library = project->mediaLibrary();
    const core::types::MediaBinId binId =
        request.binId.value_or(library.rootBinId());

    if (library.findBin(binId) == nullptr)
    {
        return core::errors::Result<ImportContext>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument, "Unknown media bin",
                "the target media bin does not exist in the active project")
                .withContext("validating media import"));
    }

    auto mediaId = core::types::MediaId::generate();

    if (!mediaId)
    {
        return core::errors::Result<ImportContext>::failure(
            mediaId.error().withContext("preparing media import"));
    }

    auto sourceId = core::types::MediaSourceId::generate();

    if (!sourceId)
    {
        return core::errors::Result<ImportContext>::failure(
            sourceId.error().withContext("preparing media import"));
    }

    ImportContext context;
    context.projectId = project->id();
    context.mediaId = mediaId.value();
    context.sourceId = sourceId.value();
    context.binId = binId;
    context.displayName = std::move(displayName).value();
    context.path = request.path;
    context.originalFileName = originalFileName;
    return core::errors::Result<ImportContext>::success(std::move(context));
}

core::errors::Result<PreparedMediaImport>
buildPreparedImport(const ImportContext &context,
                    const media::probe::ProbeResult &result)
{
    if (!result.media.has_value())
    {
        if (result.failure.has_value())
        {
            return core::errors::Result<PreparedMediaImport>::failure(
                probeFailureError(*result.failure, "preparing media import"));
        }

        return core::errors::Result<PreparedMediaImport>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InternalFailure,
                "Media probe returned no result",
                "the probe result contained neither media nor a failure")
                .withContext("preparing media import"));
    }

    const media::probe::ProbedMedia &probed = *result.media;

    media::MediaSourceInfo info;
    info.originalFileName = context.originalFileName;
    info.sourceType = media::MediaSourceType::LocalFile;
    info.category = probed.category;
    info.status = media::MetadataStatus::NotAnalyzed;

    auto location = media::MediaLocation::create(
        context.path, context.path, media::MediaAvailability::Available);

    if (!location)
    {
        return core::errors::Result<PreparedMediaImport>::failure(
            location.error().withContext("preparing media import"));
    }

    info.location = std::move(location).value();

    auto source =
        media::MediaSource::create(context.sourceId, std::move(info));

    if (!source)
    {
        return core::errors::Result<PreparedMediaImport>::failure(
            source.error().withContext("preparing media import"));
    }

    auto applied =
        media::probe::applyToMediaSource(source.value(), probed);

    if (!applied)
    {
        return core::errors::Result<PreparedMediaImport>::failure(
            applied.error().withContext("applying probed media metadata"));
    }

    PreparedMediaImport prepared;
    prepared.projectId = context.projectId;
    prepared.mediaId = context.mediaId;
    prepared.sourceId = context.sourceId;
    prepared.binId = context.binId;
    prepared.displayName = context.displayName;
    prepared.source = std::move(applied).value();
    return core::errors::Result<PreparedMediaImport>::success(
        std::move(prepared));
}

} // namespace

MediaImportService::MediaImportService(
    ProjectSession &session,
    media::probe::ProbeService &probeService) noexcept
    : session_(session), probeService_(probeService)
{
}

core::errors::Result<PreparedMediaImport>
MediaImportService::prepareImport(const ImportMediaRequest &request,
                                  const media::probe::ProbeOptions &options)
{
    auto context = makeImportContext(session_, request);

    if (!context)
    {
        return core::errors::Result<PreparedMediaImport>::failure(
            context.error());
    }

    const media::probe::ProbeResult result =
        probeService_.probeOne(request.path, options);

    return buildPreparedImport(context.value(), result);
}

core::errors::Result<ImportedMedia>
MediaImportService::importMedia(const ImportMediaRequest &request,
                                const media::probe::ProbeOptions &options)
{
    auto prepared = prepareImport(request, options);

    if (!prepared)
    {
        return core::errors::Result<ImportedMedia>::failure(prepared.error());
    }

    return commitImport(std::move(prepared).value());
}

core::errors::Result<std::shared_ptr<media::probe::ProbeTask>>
MediaImportService::prepareImportAsync(
    ImportMediaRequest request, PreparedMediaImportCallback completion,
    const media::probe::ProbeOptions &options)
{
    auto contextResult = makeImportContext(session_, request);

    if (!contextResult)
    {
        return core::errors::Result<
            std::shared_ptr<media::probe::ProbeTask>>::failure(
            contextResult.error());
    }

    ImportContext context = std::move(contextResult).value();
    std::vector<std::filesystem::path> paths;
    paths.push_back(context.path);

    auto task = probeService_.probeAsync(
        std::move(paths), options,
        [context = std::move(context),
         completion = std::move(completion)](
            const media::probe::ProbeBatchResult &batch) mutable {
            core::errors::Result<PreparedMediaImport> prepared =
                [&]() -> core::errors::Result<PreparedMediaImport> {
                if (batch.failure.has_value())
                {
                    return core::errors::Result<PreparedMediaImport>::failure(
                        probeFailureError(*batch.failure,
                                          "preparing media import"));
                }

                if (batch.cancelled)
                {
                    return core::errors::Result<PreparedMediaImport>::failure(
                        detail::applicationError(
                            core::errors::ErrorCode::OperationCancelled,
                            "Media import probe was cancelled",
                            "the asynchronous probe did not finish")
                            .withContext("preparing media import"));
                }

                if (batch.results.size() != 1u)
                {
                    return core::errors::Result<PreparedMediaImport>::failure(
                        detail::applicationError(
                            core::errors::ErrorCode::InternalFailure,
                            "Media probe returned an unexpected batch",
                            "exactly one probe result was expected")
                            .withContext("preparing media import"));
                }

                return buildPreparedImport(context, batch.results.front());
            }();

            if (completion)
            {
                completion(std::move(prepared));
            }
        });

    if (!task)
    {
        return core::errors::Result<
            std::shared_ptr<media::probe::ProbeTask>>::failure(
            probeFailureError(task.error(),
                              "starting asynchronous media probe"));
    }

    return core::errors::Result<
        std::shared_ptr<media::probe::ProbeTask>>::success(
        std::move(task).value());
}

core::errors::Result<ImportedMedia>
MediaImportService::commitImport(PreparedMediaImport prepared)
{
    const project::ProjectDocument *project = session_.project();

    if (project == nullptr)
    {
        return core::errors::Result<ImportedMedia>::failure(
            detail::applicationError(
                core::errors::ErrorCode::ResourceUnavailable,
                "No active project",
                "media can only be committed while a project is open")
                .withContext("importing media"));
    }

    if (project->id() != prepared.projectId)
    {
        return core::errors::Result<ImportedMedia>::failure(
            detail::applicationError(
                core::errors::ErrorCode::OperationCancelled,
                "Prepared media import is stale",
                "the active project changed before the import was committed")
                .withContext("importing media"));
    }

    if (!prepared.mediaId.isValid() || !prepared.sourceId.isValid() ||
        !prepared.binId.isValid())
    {
        return core::errors::Result<ImportedMedia>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid prepared media import",
                "media, source, and bin identities must be valid")
                .withContext("importing media"));
    }

    if (!prepared.source.isValid() ||
        prepared.source.id() != prepared.sourceId)
    {
        return core::errors::Result<ImportedMedia>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid prepared media import",
                "the prepared media source is invalid or has the wrong "
                "identity")
                .withContext("importing media"));
    }

    const auto displayName =
        project::validateObjectName(prepared.displayName, "media asset");

    if (!displayName)
    {
        return core::errors::Result<ImportedMedia>::failure(
            displayName.error().withContext("importing media"));
    }

    if (project->mediaLibrary().findBin(prepared.binId) == nullptr)
    {
        return core::errors::Result<ImportedMedia>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument, "Unknown media bin",
                "the target media bin no longer exists in the active project")
                .withContext("importing media"));
    }

    const media::MetadataStatus metadataStatus = prepared.source.status();
    project::ProjectDocument candidate = *project;

    const auto addedSource =
        candidate.mediaCatalog().addSource(std::move(prepared.source));

    if (!addedSource)
    {
        return core::errors::Result<ImportedMedia>::failure(
            addedSource.error().withContext("importing media"));
    }

    project::MediaAssetInfo assetInfo;
    assetInfo.sourceId = prepared.sourceId;
    assetInfo.displayName = prepared.displayName;
    assetInfo.binId = prepared.binId;
    assetInfo.importedAt = session_.currentTime();

    auto asset = project::MediaAsset::create(prepared.mediaId, std::move(assetInfo));

    if (!asset)
    {
        return core::errors::Result<ImportedMedia>::failure(
            asset.error().withContext("importing media"));
    }

    const auto addedAsset =
        candidate.mediaLibrary().addAsset(std::move(asset).value());

    if (!addedAsset)
    {
        return core::errors::Result<ImportedMedia>::failure(
            addedAsset.error().withContext("importing media"));
    }

    const auto committed = session_.replaceProject(std::move(candidate));

    if (!committed)
    {
        return core::errors::Result<ImportedMedia>::failure(
            committed.error().withContext("importing media"));
    }

    ImportedMedia imported;
    imported.mediaId = prepared.mediaId;
    imported.sourceId = prepared.sourceId;
    imported.binId = prepared.binId;
    imported.metadataStatus = metadataStatus;
    return core::errors::Result<ImportedMedia>::success(imported);
}

bool MediaImportService::sourcePathAlreadyImported(
    const std::filesystem::path &path) const
{
    const project::ProjectDocument *project = session_.project();
    if (project == nullptr)
    {
        return false;
    }

    std::error_code ec;
    const std::filesystem::path absolute =
        std::filesystem::absolute(path, ec);

    const auto &sources = project->mediaCatalog().sources();
    for (const media::MediaSource &source : sources)
    {
        const media::MediaLocation &location = source.location();
        if (location.currentPath() == path ||
            location.originalPath() == path ||
            (ec == std::error_code{} && location.currentPath() == absolute) ||
            (ec == std::error_code{} && location.originalPath() == absolute))
        {
            return true;
        }
    }
    return false;
}

core::errors::Result<MediaImportBatchResult>
MediaImportService::importMediaBatch(
    const MediaImportBatchRequest &request,
    const media::probe::ProbeOptions &options)
{
    const project::ProjectDocument *project = session_.project();

    if (project == nullptr)
    {
        return core::errors::Result<MediaImportBatchResult>::failure(
            detail::applicationError(
                core::errors::ErrorCode::ResourceUnavailable,
                "No active project",
                "media can only be imported while a project is open")
                .withContext("preparing media batch import"));
    }

    if (request.paths.empty())
    {
        return core::errors::Result<MediaImportBatchResult>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid media import batch request",
                "the batch contains no source paths")
                .withContext("preparing media batch import"));
    }

    // Validate every path up front so obviously invalid entries are reported
    // without probing. Duplicate paths within the request are collapsed.
    std::vector<std::filesystem::path> uniquePaths;
    uniquePaths.reserve(request.paths.size());

    for (const std::filesystem::path &path : request.paths)
    {
        if (path.empty())
        {
            continue;
        }

        bool duplicate = false;
        for (const std::filesystem::path &existing : uniquePaths)
        {
            if (existing == path)
            {
                duplicate = true;
                break;
            }
        }

        if (!duplicate)
        {
            uniquePaths.push_back(path);
        }
    }

    if (uniquePaths.empty())
    {
        return core::errors::Result<MediaImportBatchResult>::failure(
            detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Invalid media import batch request",
                "the batch contains no valid source paths")
                .withContext("preparing media batch import"));
    }

    MediaImportBatchResult batchResult;
    batchResult.results.reserve(uniquePaths.size());

    for (const std::filesystem::path &path : uniquePaths)
    {
        // Honour cancellation between files.
        if (options.timeout.count() == 0)
        {
            batchResult.cancelled = true;
            break;
        }

        // Duplicate detection: skip source paths already in the catalog.
        if (request.duplicateHandling == DuplicateHandling::Skip &&
            sourcePathAlreadyImported(path))
        {
            ImportedFileResult result;
            result.path = path;
            result.kind = ImportFileResultKind::AlreadyImported;
            batchResult.results.push_back(std::move(result));
            ++batchResult.skippedCount;
            continue;
        }

        // Validate that the path exists and is readable before probing.
        std::error_code fileEc;
        if (!std::filesystem::exists(path, fileEc) || fileEc)
        {
            ImportedFileResult result;
            result.path = path;
            result.kind = ImportFileResultKind::Invalid;
            result.error = detail::applicationError(
                core::errors::ErrorCode::FileNotFound,
                "Media file not found",
                "the source path does not exist: " + path.string())
                .withContext("importing media batch");
            batchResult.results.push_back(std::move(result));
            ++batchResult.failedCount;
            continue;
        }

        std::error_code permEc;
        std::filesystem::file_status status =
            std::filesystem::status(path, permEc);
        if (permEc ||
            (status.type() != std::filesystem::file_type::regular &&
             status.type() != std::filesystem::file_type::symlink &&
             status.type() != std::filesystem::file_type::unknown))
        {
            ImportedFileResult result;
            result.path = path;
            result.kind = ImportFileResultKind::Invalid;
            result.error = detail::applicationError(
                core::errors::ErrorCode::InvalidArgument,
                "Not a regular file",
                "the source path is not a regular file: " + path.string())
                .withContext("importing media batch");
            batchResult.results.push_back(std::move(result));
            ++batchResult.failedCount;
            continue;
        }

        ImportMediaRequest singleRequest;
        singleRequest.path = path;
        singleRequest.binId = request.binId;

        auto prepared = prepareImport(singleRequest, options);

        if (!prepared)
        {
            ImportedFileResult result;
            result.path = path;

            const core::errors::Error &err = prepared.error();
            const core::errors::ErrorCode code = err.code();

            if (code == core::errors::ErrorCode::FileNotFound)
            {
                result.kind = ImportFileResultKind::Invalid;
            }
            else if (code == core::errors::ErrorCode::FileAccessDenied)
            {
                result.kind = ImportFileResultKind::PermissionDenied;
            }
            else if (code == core::errors::ErrorCode::MediaProbeBackendFailure ||
                     code == core::errors::ErrorCode::MediaProbeInvalidOutput ||
                     code == core::errors::ErrorCode::MediaProbeMissingMetadata ||
                     code == core::errors::ErrorCode::MediaProbeNoStreams)
            {
                result.kind = ImportFileResultKind::Unsupported;
            }
            else
            {
                result.kind = ImportFileResultKind::ProbeFailed;
            }

            result.error = err;
            batchResult.results.push_back(std::move(result));
            ++batchResult.failedCount;
            continue;
        }

        auto committed = commitImport(std::move(prepared).value());

        if (!committed)
        {
            ImportedFileResult result;
            result.path = path;

            const core::errors::Error &err = committed.error();
            const core::errors::ErrorCode code = err.code();

            if (code == core::errors::ErrorCode::DuplicateMediaSource)
            {
                result.kind = ImportFileResultKind::AlreadyImported;
                ++batchResult.skippedCount;
            }
            else
            {
                result.kind = ImportFileResultKind::ProbeFailed;
                result.error = err;
                ++batchResult.failedCount;
            }

            batchResult.results.push_back(std::move(result));
            continue;
        }

        ImportedFileResult result;
        result.path = path;
        result.kind = ImportFileResultKind::Imported;
        result.mediaId = committed.value().mediaId;
        result.sourceId = committed.value().sourceId;
        batchResult.results.push_back(std::move(result));
        ++batchResult.importedCount;
    }

    return core::errors::Result<MediaImportBatchResult>::success(
        std::move(batchResult));
}

} // namespace keymist::application
