#include "ApplicationTestSupport.h"

#include "TemporaryDirectory.h"

#include "keymist/application/ProjectSession.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/project/MediaAsset.h"
#include "keymist/project/ProjectMetadata.h"
#include "keymist/project_io/ProjectFile.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

namespace keymist::application
{
namespace
{

using core::errors::ErrorCode;
using core::types::Version;
constexpr Version kApplicationVersion{0, 1, 0};
using keymist::test::TemporaryDirectory;
using test_support::kMalformedJson;
using test_support::wallClock;
using test_support::writeFile;

class ProjectSessionTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        now_ = wallClock(1700000000);
        session_ = std::make_unique<ProjectSession>(
            kApplicationVersion, [this]() { return now_; });
    }

    project::WallClockTime now_;
    std::unique_ptr<ProjectSession> session_;
};

TEST_F(ProjectSessionTest, StartsWithoutActiveProjectAndRejectsProjectOperations)
{
    EXPECT_FALSE(session_->hasProject());
    EXPECT_EQ(session_->project(), nullptr);
    EXPECT_FALSE(session_->filePath().has_value());
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(session_->validationReport(), nullptr);
    EXPECT_FALSE(session_->validate().hasErrors());
    EXPECT_EQ(session_->currentTime(), now_);

    const auto saved = session_->save();
    ASSERT_FALSE(saved);
    EXPECT_EQ(saved.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_EQ(saved.error().module(), "application");

    const auto savedAs = session_->saveAs("project.keymist");
    ASSERT_FALSE(savedAs);
    EXPECT_EQ(savedAs.error().code(), ErrorCode::ResourceUnavailable);

    const auto replaced = session_->replaceProject(project::ProjectDocument{});
    ASSERT_FALSE(replaced);
    EXPECT_EQ(replaced.error().code(), ErrorCode::ResourceUnavailable);

    const auto closed = session_->close();
    EXPECT_TRUE(closed);
    EXPECT_FALSE(session_->hasProject());
}

TEST_F(ProjectSessionTest, CreatesNewProjectAndTracksUnsavedState)
{
    const auto created = session_->createNew("My Project");
    ASSERT_TRUE(created) << created.error().format();

    ASSERT_NE(session_->project(), nullptr);
    EXPECT_TRUE(session_->hasProject());
    EXPECT_TRUE(session_->isModified());
    EXPECT_FALSE(session_->filePath().has_value());

    const project::ProjectDocument &project = *session_->project();
    EXPECT_TRUE(project.id().isValid());
    EXPECT_EQ(project.metadata().name(), "My Project");
    EXPECT_EQ(project.metadata().createdAt(), now_);
    EXPECT_EQ(project.metadata().modifiedAt(), now_);
    EXPECT_EQ(project.metadata().applicationVersion(), kApplicationVersion);
    EXPECT_TRUE(project.settings().isValid());
    EXPECT_TRUE(project.sequences().empty());
    EXPECT_EQ(project.mediaLibrary().bins().size(), 1u);
    EXPECT_EQ(project.mediaLibrary().findBin(project.mediaLibrary().rootBinId())
                  ->name(),
              "Media");
    EXPECT_TRUE(project.mediaCatalog().sources().empty());

    ASSERT_NE(session_->validationReport(), nullptr);
    EXPECT_FALSE(session_->validationReport()->hasErrors());
    EXPECT_FALSE(session_->validate().hasErrors());

    const auto customRoot = session_->createNew("Custom Root", true, "Footage");
    ASSERT_TRUE(customRoot) << customRoot.error().format();
    ASSERT_NE(session_->project(), nullptr);
    const auto &library = session_->project()->mediaLibrary();
    EXPECT_EQ(library.findBin(library.rootBinId())->name(), "Footage");
    EXPECT_TRUE(session_->isModified());
}

TEST_F(ProjectSessionTest, RejectsInvalidNewProjectWithoutReplacingCurrent)
{
    ASSERT_TRUE(session_->createNew("First"));
    const project::ProjectDocument before = *session_->project();

    const auto invalid = session_->createNew("", true, "Media");
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_TRUE(session_->isModified());

    const auto invalidRoot = session_->createNew("Second", true, "");
    ASSERT_FALSE(invalidRoot);
    EXPECT_EQ(invalidRoot.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_TRUE(session_->isModified());
}

TEST_F(ProjectSessionTest, ProtectsUnsavedChangesBeforeReplacingOrClosing)
{
    ASSERT_TRUE(session_->createNew("First"));
    const project::ProjectDocument before = *session_->project();

    const auto replaced = session_->createNew("Second");
    ASSERT_FALSE(replaced);
    EXPECT_EQ(replaced.error().code(), ErrorCode::OperationCancelled);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_TRUE(session_->isModified());

    const auto closed = session_->close();
    ASSERT_FALSE(closed);
    EXPECT_EQ(closed.error().code(), ErrorCode::OperationCancelled);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_TRUE(session_->isModified());

    const auto discarded = session_->createNew("Second", true);
    ASSERT_TRUE(discarded);
    EXPECT_EQ(session_->project()->metadata().name(), "Second");
    EXPECT_TRUE(session_->isModified());

    const auto closedDiscarded = session_->close(true);
    EXPECT_TRUE(closedDiscarded);
    EXPECT_FALSE(session_->hasProject());
    EXPECT_FALSE(session_->filePath().has_value());
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(session_->validationReport(), nullptr);
}

TEST_F(ProjectSessionTest, SavesNewProjectUpdatesMetadataAndReloadsIdentically)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "saved.keymist";

    ASSERT_TRUE(session_->createNew("Save Test"));
    const project::WallClockTime createdAt = now_;

    now_ = wallClock(1700000100);
    const auto saved = session_->saveAs(path);
    ASSERT_TRUE(saved) << saved.error().format();

    EXPECT_NE(session_->project(), nullptr);
    EXPECT_FALSE(session_->isModified());
    ASSERT_TRUE(session_->filePath().has_value());
    EXPECT_EQ(*session_->filePath(), path);
    EXPECT_EQ(session_->project()->metadata().createdAt(), createdAt);
    EXPECT_EQ(session_->project()->metadata().modifiedAt(), now_);
    EXPECT_TRUE(std::filesystem::exists(path));

    const auto loaded = project_io::loadProject(path);
    ASSERT_TRUE(loaded) << loaded.error().format();
    EXPECT_EQ(loaded.value().document, *session_->project());
    EXPECT_FALSE(loaded.value().validation.hasErrors());

    // Saving an already-clean project is valid and does not bump modifiedAt.
    now_ = wallClock(1700000200);
    ASSERT_TRUE(session_->save());
    EXPECT_EQ(session_->project()->metadata().modifiedAt(), wallClock(1700000100));
    EXPECT_FALSE(session_->isModified());

    // A real change marks the session dirty, and save() advances modifiedAt
    // using the injected clock.
    project::ProjectDocument candidate = *session_->project();
    const auto renamedMetadata =
        candidate.metadata().withName("Renamed Project");
    ASSERT_TRUE(renamedMetadata);
    ASSERT_TRUE(candidate.setMetadata(renamedMetadata.value()));
    ASSERT_TRUE(session_->replaceProject(std::move(candidate)));
    EXPECT_TRUE(session_->isModified());
    EXPECT_EQ(session_->project()->metadata().modifiedAt(),
              wallClock(1700000100));

    now_ = wallClock(1700000300);
    ASSERT_TRUE(session_->save());
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(session_->project()->metadata().modifiedAt(), now_);
    EXPECT_EQ(session_->project()->metadata().name(), "Renamed Project");

    const auto reloaded = project_io::loadProject(path);
    ASSERT_TRUE(reloaded) << reloaded.error().format();
    EXPECT_EQ(reloaded.value().document, *session_->project());
}

TEST_F(ProjectSessionTest, SaveWithoutPathAndInvalidSaveAsPreserveState)
{
    ASSERT_TRUE(session_->createNew("Unsaved"));
    const project::ProjectDocument before = *session_->project();

    const auto noPath = session_->save();
    ASSERT_FALSE(noPath);
    EXPECT_EQ(noPath.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_TRUE(session_->isModified());
    EXPECT_FALSE(session_->filePath().has_value());

    const auto emptyPath = session_->saveAs({});
    ASSERT_FALSE(emptyPath);
    EXPECT_EQ(emptyPath.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_TRUE(session_->isModified());

    const TemporaryDirectory directory;
    const std::filesystem::path missingParent =
        directory.path() / "does-not-exist" / "project.keymist";
    const auto failedWrite = session_->saveAs(missingParent);
    ASSERT_FALSE(failedWrite);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_TRUE(session_->isModified());
    EXPECT_FALSE(session_->filePath().has_value());

    // A later saveAs succeeds with the same session state.
    const std::filesystem::path validPath = directory / "valid.keymist";
    ASSERT_TRUE(session_->saveAs(validPath));
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(*session_->filePath(), validPath);
}

TEST_F(ProjectSessionTest, FailedSaveAsPreservesExistingPathAndDirtyDocument)
{
    const TemporaryDirectory directory;
    const std::filesystem::path originalPath = directory / "original.keymist";
    const std::filesystem::path failedPath =
        directory / "missing-parent" / "other.keymist";

    ASSERT_TRUE(session_->createNew("Original"));
    ASSERT_TRUE(session_->saveAs(originalPath));

    project::ProjectDocument candidate = *session_->project();
    const auto editedMetadata = candidate.metadata().withName("Edited");
    ASSERT_TRUE(editedMetadata);
    ASSERT_TRUE(candidate.setMetadata(editedMetadata.value()));
    ASSERT_TRUE(session_->replaceProject(std::move(candidate)));
    ASSERT_TRUE(session_->isModified());

    const project::ProjectDocument dirtyBefore = *session_->project();
    const auto failed = session_->saveAs(failedPath);
    ASSERT_FALSE(failed);

    EXPECT_EQ(*session_->project(), dirtyBefore);
    EXPECT_TRUE(session_->isModified());
    ASSERT_TRUE(session_->filePath().has_value());
    EXPECT_EQ(*session_->filePath(), originalPath);

    const auto loaded = project_io::loadProject(originalPath);
    ASSERT_TRUE(loaded);
    EXPECT_EQ(loaded.value().document.metadata().name(), "Original");
}

TEST_F(ProjectSessionTest, SaveFailsWhenClockPrecedesCreationAndPreservesDirtyState)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "clock.keymist";

    ASSERT_TRUE(session_->createNew("Clock Test"));
    now_ = wallClock(1600000000);

    const auto saved = session_->saveAs(path);
    ASSERT_FALSE(saved);
    EXPECT_TRUE(session_->isModified());
    EXPECT_FALSE(session_->filePath().has_value());
    EXPECT_FALSE(std::filesystem::exists(path));
    EXPECT_EQ(session_->project()->metadata().modifiedAt(),
              wallClock(1700000000));
}

TEST_F(ProjectSessionTest, OpensValidProjectAndRejectsMissingAndMalformedFiles)
{
    const TemporaryDirectory directory;
    const std::filesystem::path validPath = directory / "source.keymist";

    {
        ProjectSession source(kApplicationVersion,
                              [this]() { return now_; });
        ASSERT_TRUE(source.createNew("Stored Project"));
        ASSERT_TRUE(source.saveAs(validPath));
    }

    ProjectSession target(kApplicationVersion, [this]() { return now_; });

    const auto empty = target.open({});
    ASSERT_FALSE(empty);
    EXPECT_EQ(empty.error().code(), ErrorCode::InvalidArgument);
    EXPECT_FALSE(target.hasProject());

    const auto missing = target.open(directory / "missing.keymist");
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error().code(), ErrorCode::FileNotFound);
    EXPECT_FALSE(target.hasProject());

    const std::filesystem::path malformedPath = directory / "malformed.keymist";
    writeFile(malformedPath, kMalformedJson);
    const auto malformed = target.open(malformedPath);
    ASSERT_FALSE(malformed);
    EXPECT_EQ(malformed.error().code(), ErrorCode::ProjectFileInvalid);
    EXPECT_FALSE(target.hasProject());

    const auto opened = target.open(validPath);
    ASSERT_TRUE(opened) << opened.error().format();
    ASSERT_NE(target.project(), nullptr);
    EXPECT_FALSE(target.isModified());
    ASSERT_TRUE(target.filePath().has_value());
    EXPECT_EQ(*target.filePath(), validPath);
    EXPECT_EQ(target.project()->metadata().name(), "Stored Project");
    ASSERT_NE(target.validationReport(), nullptr);
    EXPECT_FALSE(target.validationReport()->hasErrors());
}

TEST_F(ProjectSessionTest, OpenFailureLeavesCurrentProjectUntouched)
{
    const TemporaryDirectory directory;
    const std::filesystem::path validPath = directory / "source.keymist";

    ProjectSession source(kApplicationVersion, [this]() { return now_; });
    ASSERT_TRUE(source.createNew("Stored Project"));
    ASSERT_TRUE(source.saveAs(validPath));

    ASSERT_TRUE(session_->createNew("Current"));
    ASSERT_TRUE(session_->saveAs(directory / "current.keymist"));
    const project::ProjectDocument before = *session_->project();

    // The current project is unmodified, so the unsaved-change guard passes.
    // The load failure must still leave the current project and clean state
    // untouched.
    const auto missing = session_->open(directory / "missing.keymist");
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error().code(), ErrorCode::FileNotFound);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_EQ(*session_->filePath(), directory / "current.keymist");
    EXPECT_FALSE(session_->isModified());

    // A modified current project is protected before any file access happens.
    project::ProjectDocument candidate = *session_->project();
    const auto dirtyMetadata = candidate.metadata().withName("Dirty");
    ASSERT_TRUE(dirtyMetadata);
    ASSERT_TRUE(candidate.setMetadata(dirtyMetadata.value()));
    ASSERT_TRUE(session_->replaceProject(std::move(candidate)));
    const project::ProjectDocument dirtyBefore = *session_->project();

    const auto protectedLoad = session_->open(validPath);
    ASSERT_FALSE(protectedLoad);
    EXPECT_EQ(protectedLoad.error().code(), ErrorCode::OperationCancelled);
    EXPECT_EQ(*session_->project(), dirtyBefore);
    EXPECT_TRUE(session_->isModified());
    EXPECT_EQ(*session_->filePath(), directory / "current.keymist");

    // An explicit discard still loads atomically: an invalid path leaves the
    // dirty project in place.
    const auto failedDiscard =
        session_->open(directory / "missing.keymist", true);
    ASSERT_FALSE(failedDiscard);
    EXPECT_EQ(*session_->project(), dirtyBefore);
    EXPECT_TRUE(session_->isModified());

    const auto discardedLoad = session_->open(validPath, true);
    ASSERT_TRUE(discardedLoad) << discardedLoad.error().format();
    EXPECT_EQ(session_->project()->metadata().name(), "Stored Project");
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(*session_->filePath(), validPath);
}

TEST_F(ProjectSessionTest, ReplaceProjectValidatesIdentityAndCandidate)
{
    ASSERT_TRUE(session_->createNew("Replace Test"));
    const TemporaryDirectory directory;
    ASSERT_TRUE(session_->saveAs(directory / "replace.keymist"));
    ASSERT_FALSE(session_->isModified());

    // An identical candidate is accepted without marking the session dirty.
    const project::ProjectDocument unchanged = *session_->project();
    ASSERT_TRUE(session_->replaceProject(unchanged));
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(*session_->project(), unchanged);

    // A changed valid candidate commits and marks the session dirty without
    // advancing modifiedAt; save() owns that metadata decision.
    project::ProjectDocument changed = *session_->project();
    const auto changedMetadata = changed.metadata().withName("Changed");
    ASSERT_TRUE(changedMetadata);
    ASSERT_TRUE(changed.setMetadata(changedMetadata.value()));
    ASSERT_TRUE(session_->replaceProject(changed));
    EXPECT_TRUE(session_->isModified());
    EXPECT_EQ(session_->project()->metadata().name(), "Changed");
    EXPECT_EQ(session_->project()->metadata().modifiedAt(), now_);
    ASSERT_NE(session_->validationReport(), nullptr);
    EXPECT_FALSE(session_->validationReport()->hasErrors());

    ASSERT_TRUE(session_->save());
    const project::ProjectDocument cleanBefore = *session_->project();

    // A different project identity is rejected.
    const auto other = project::ProjectDocument::createEmpty(
        "Other", now_, kApplicationVersion);
    ASSERT_TRUE(other);
    const auto wrongIdentity = session_->replaceProject(other.value());
    ASSERT_FALSE(wrongIdentity);
    EXPECT_EQ(wrongIdentity.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session_->project(), cleanBefore);
    EXPECT_FALSE(session_->isModified());

    // A candidate that fails project validation is rejected atomically. A
    // media asset referencing a missing source is structurally valid for the
    // library but fails project validation.
    project::ProjectDocument invalid = *session_->project();
    const auto assetId = core::types::MediaId::generate();
    const auto sourceId = core::types::MediaSourceId::generate();
    ASSERT_TRUE(assetId);
    ASSERT_TRUE(sourceId);
    project::MediaAssetInfo info;
    info.sourceId = sourceId.value();
    info.displayName = "Dangling Asset";
    info.binId = invalid.mediaLibrary().rootBinId();
    info.importedAt = now_;
    const auto asset = project::MediaAsset::create(assetId.value(), info);
    ASSERT_TRUE(asset);
    ASSERT_TRUE(invalid.mediaLibrary().addAsset(asset.value()));

    const auto rejected = session_->replaceProject(std::move(invalid));
    ASSERT_FALSE(rejected);
    EXPECT_EQ(rejected.error().code(), ErrorCode::InvalidProject);
    EXPECT_EQ(*session_->project(), cleanBefore);
    EXPECT_FALSE(session_->isModified());
}

TEST_F(ProjectSessionTest, CloseProtectsModifiedProjectAndIsIdempotent)
{
    ASSERT_TRUE(session_->createNew("Close Test"));
    const project::ProjectDocument before = *session_->project();

    const auto protectedClose = session_->close();
    ASSERT_FALSE(protectedClose);
    EXPECT_EQ(protectedClose.error().code(), ErrorCode::OperationCancelled);
    EXPECT_EQ(*session_->project(), before);
    EXPECT_TRUE(session_->isModified());

    ASSERT_TRUE(session_->close(true));
    EXPECT_FALSE(session_->hasProject());
    EXPECT_FALSE(session_->isModified());
    EXPECT_EQ(session_->project(), nullptr);
    EXPECT_EQ(session_->validationReport(), nullptr);

    EXPECT_TRUE(session_->close());
    EXPECT_TRUE(session_->close(true));
    EXPECT_FALSE(session_->hasProject());
}

} // namespace
} // namespace keymist::application
