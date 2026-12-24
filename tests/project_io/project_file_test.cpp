#include "ProjectIoTestSupport.h"

#include "TemporaryDirectory.h"
#include "keymist/project_io/ProjectFile.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>

namespace keymist::project_io
{
namespace
{

using namespace keymist::project;
using test::TemporaryDirectory;
using test_support::makeRichProject;

std::string readFileText(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::binary);

    if (!stream)
    {
        return {};
    }

    return std::string(std::istreambuf_iterator<char>(stream),
                       std::istreambuf_iterator<char>());
}

void writeFileText(const std::filesystem::path &path, std::string_view text)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(stream.good());
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.close();
    ASSERT_TRUE(stream.good());
}

TEST(ProjectFileTest, SaveAndLoadRoundTrip)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "project.keymist";
    const ProjectDocument project = makeRichProject();

    const auto saved = saveProject(project, path);
    ASSERT_TRUE(saved) << saved.error().format();
    ASSERT_TRUE(std::filesystem::exists(path));

    const auto loaded = loadProject(path);
    ASSERT_TRUE(loaded) << loaded.error().format();

    EXPECT_EQ(loaded.value().document, project);
    EXPECT_FALSE(loaded.value().validation.hasErrors());
}

TEST(ProjectFileTest, FileContentMatchesSerializationImage)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "project.keymist";
    const ProjectDocument project = makeRichProject();

    const auto expected = serializeProject(project);
    ASSERT_TRUE(expected);
    ASSERT_TRUE(saveProject(project, path));

    EXPECT_EQ(readFileText(path), expected.value());
}

TEST(ProjectFileTest, SaveDoesNotMutateDocument)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "project.keymist";
    const ProjectDocument project = makeRichProject();
    const ProjectDocument before = project;

    ASSERT_TRUE(saveProject(project, path));

    EXPECT_EQ(project, before);
    EXPECT_EQ(project.metadata().modifiedAt(), before.metadata().modifiedAt());
}

TEST(ProjectFileTest, FailedSavePreservesPreviousFile)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "project.keymist";
    const ProjectDocument project = makeRichProject();

    ASSERT_TRUE(saveProject(project, path));

    const std::string previousBytes = readFileText(path);
    const auto previousTime = std::filesystem::last_write_time(path);

    const auto failed = saveProject(ProjectDocument{}, path);
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error().code(),
              core::errors::ErrorCode::InvalidProject);

    EXPECT_EQ(readFileText(path), previousBytes);
    EXPECT_EQ(std::filesystem::last_write_time(path), previousTime);
}

TEST(ProjectFileTest, FailedSaveLeavesNoTemporaryFile)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "project.keymist";

    ASSERT_FALSE(saveProject(ProjectDocument{}, path));
    ASSERT_FALSE(std::filesystem::exists(path));

    for (const auto &entry :
         std::filesystem::directory_iterator(directory.path()))
    {
        const std::string name = entry.path().filename().string();
        EXPECT_EQ(name.find(".tmp-"), std::string::npos)
            << "unexpected temporary file: " << name;
    }
}

TEST(ProjectFileTest, SaveFailsWhenDestinationDirectoryIsMissing)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path =
        directory / "missing-directory" / "project.keymist";

    const auto saved = saveProject(makeRichProject(), path);
    ASSERT_FALSE(saved);
    EXPECT_EQ(saved.error().code(),
              core::errors::ErrorCode::FileWriteFailed);
    EXPECT_FALSE(std::filesystem::exists(path));
}

TEST(ProjectFileTest, SaveFailsWhenDestinationIsDirectory)
{
    const TemporaryDirectory directory;

    const auto saved = saveProject(makeRichProject(), directory.path());
    ASSERT_FALSE(saved);
    EXPECT_EQ(saved.error().code(),
              core::errors::ErrorCode::FileWriteFailed);
}

TEST(ProjectFileTest, LoadMissingFileFails)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "absent.keymist";

    const auto loaded = loadProject(path);
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::FileNotFound);
}

TEST(ProjectFileTest, LoadDirectoryFails)
{
    const TemporaryDirectory directory;

    const auto loaded = loadProject(directory.path());
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::FileReadFailed);
}

TEST(ProjectFileTest, LoadCorruptFileFails)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "corrupt.keymist";

    writeFileText(path, "this is not a keymist project");

    const auto loaded = loadProject(path);
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectFileTest, LoadTruncatedFileFails)
{
    const TemporaryDirectory directory;
    const std::filesystem::path path = directory / "truncated.keymist";

    std::string json;
    const auto serialized = serializeProject(makeRichProject());
    ASSERT_TRUE(serialized);
    json = serialized.value().substr(0, serialized.value().size() / 2);
    writeFileText(path, json);

    const auto loaded = loadProject(path);
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectFileTest, ResolveRelativePathAgainstProjectDirectory)
{
    const std::filesystem::path directory =
        std::filesystem::current_path() / "projects" / "example";
    const std::filesystem::path projectPath = directory / "project.keymist";

    const std::filesystem::path resolved =
        resolveMediaPath(std::filesystem::path("media/clip.mp4"), projectPath);

    EXPECT_EQ(resolved,
              (directory / "media" / "clip.mp4").lexically_normal());
    EXPECT_TRUE(resolved.is_absolute());
}

TEST(ProjectFileTest, ResolveRelativeParentTraversalIsLexical)
{
    const std::filesystem::path directory =
        std::filesystem::current_path() / "projects" / "example";
    const std::filesystem::path projectPath =
        directory / "sequences" / "project.keymist";

    const std::filesystem::path resolved = resolveMediaPath(
        std::filesystem::path("../media/./clip.mp4"), projectPath);

    EXPECT_EQ(resolved, (directory / "media" / "clip.mp4").lexically_normal());
}

TEST(ProjectFileTest, ResolveAbsolutePathStaysAbsolute)
{
    const TemporaryDirectory directory;
    const std::filesystem::path stored = directory / "media" / "clip.mp4";

    const std::filesystem::path resolved =
        resolveMediaPath(stored, directory / "project.keymist");

    EXPECT_EQ(resolved, stored.lexically_normal());
    EXPECT_TRUE(resolved.is_absolute());
}

TEST(ProjectFileTest, ResolveEmptyPathStaysEmpty)
{
    const TemporaryDirectory directory;

    EXPECT_TRUE(
        resolveMediaPath(std::filesystem::path{}, directory / "p.keymist")
            .empty());
}

TEST(ProjectFileTest, ResolveWithoutProjectDirectoryKeepsRelativePath)
{
    const std::filesystem::path resolved = resolveMediaPath(
        std::filesystem::path("media/clip.mp4"),
        std::filesystem::path("project.keymist"));

    EXPECT_EQ(resolved, std::filesystem::path("media/clip.mp4"));
}

#ifdef _WIN32
TEST(ProjectFileTest, ResolveWindowsDrivePathStaysAbsolute)
{
    const std::filesystem::path stored(L"D:\\Media\\\u30af\u30ea\u30c3\u30d7.mp4");

    const std::filesystem::path resolved =
        resolveMediaPath(stored, std::filesystem::path(L"C:\\Projects\\p.kmp"));

    EXPECT_TRUE(resolved.is_absolute());
    EXPECT_EQ(resolved, stored.lexically_normal());
}

TEST(ProjectFileTest, ResolveUncPathStaysAbsolute)
{
    const std::filesystem::path stored(
        L"\\\\server\\share\\media\\clip.mp4");

    const std::filesystem::path resolved =
        resolveMediaPath(stored, std::filesystem::path(L"C:\\Projects\\p.kmp"));

    EXPECT_TRUE(resolved.is_absolute());
    EXPECT_EQ(resolved, stored.lexically_normal());
}
#endif

} // namespace
} // namespace keymist::project_io
