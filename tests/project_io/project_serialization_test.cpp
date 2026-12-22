#include "ProjectIoTestSupport.h"

#include "keymist/project_io/ProjectFile.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::project_io
{
namespace
{

using namespace keymist::project;
using test_support::makeRichProject;

std::string replaceAt(std::string text, std::size_t position,
                      std::size_t length, std::string_view replacement)
{
    EXPECT_NE(position, std::string::npos);

    if (position != std::string::npos)
    {
        text.replace(position, length, replacement);
    }

    return text;
}

// Replaces the top-level formatVersion value. The writer emits it before the
// project body, so the first match after the key is the header value.
std::string withFormatVersion(std::string json, std::string_view version)
{
    const std::size_t key = json.find("\"formatVersion\"");
    EXPECT_NE(key, std::string::npos);
    const std::size_t value = json.find("\"1.0.0\"", key);
    EXPECT_NE(value, std::string::npos);

    return replaceAt(std::move(json), value, std::string("\"1.0.0\"").size(),
                     "\"" + std::string(version) + "\"");
}

std::string richJson()
{
    const auto serialized = serializeProject(makeRichProject());
    EXPECT_TRUE(serialized) << serialized.error().format();
    return serialized.valueOr(std::string{});
}

TEST(ProjectSerializationTest, RichProjectRoundTripsExactly)
{
    const ProjectDocument project = makeRichProject();

    const auto serialized = serializeProject(project);
    ASSERT_TRUE(serialized) << serialized.error().format();

    const auto loaded = deserializeProject(serialized.value());
    ASSERT_TRUE(loaded) << loaded.error().format();

    EXPECT_EQ(loaded.value().document, project);
    EXPECT_FALSE(loaded.value().validation.hasErrors());
}

TEST(ProjectSerializationTest, EmptyProjectRoundTrips)
{
    const auto created = ProjectDocument::createEmpty(
        "Empty Project", test_support::wallClock(1600000000),
        core::types::Version{0, 1, 0});
    ASSERT_TRUE(created) << created.error().format();

    const auto serialized = serializeProject(created.value());
    ASSERT_TRUE(serialized);
    const auto loaded = deserializeProject(serialized.value());
    ASSERT_TRUE(loaded) << loaded.error().format();

    EXPECT_EQ(loaded.value().document, created.value());
    EXPECT_TRUE(loaded.value().document.sequences().empty());
    EXPECT_FALSE(loaded.value().validation.hasErrors());
}

TEST(ProjectSerializationTest, SourceWithoutOptionalMetadataRoundTrips)
{
    media::MediaSourceInfo info;
    info.originalFileName = "camera.mov";
    info.sourceType = media::MediaSourceType::LocalFile;
    info.category = media::MediaCategory::Unknown;
    info.location = test_support::makeLocation(
        std::filesystem::path("camera.mov"),
        std::filesystem::path("camera.mov"),
        media::MediaAvailability::Unknown);

    const auto source = media::MediaSource::create(
        test_support::id<core::types::MediaSourceId>(
            "018f0a1e-7b2c-7a4d-8e9f-0000000000a1"),
        info);
    ASSERT_TRUE(source);

    media::MediaCatalog catalog;
    ASSERT_TRUE(catalog.addSource(source.value()));

    const auto metadata = ProjectMetadata::create(
        "Minimal", test_support::wallClock(0), core::types::Version{0, 1, 0});
    ASSERT_TRUE(metadata);

    const auto settings = ProjectSettings::create(
        test_support::makeConfig(1280, 720, 24, 1,
                                 core::video::VideoScan::progressive()));
    ASSERT_TRUE(settings);

    const auto document = ProjectDocument::create(
        test_support::id<core::types::ProjectId>(
            "018f0a1e-7b2c-7a4d-8e9f-0000000000a2"),
        metadata.value(), settings.value(), std::move(catalog));
    ASSERT_TRUE(document);

    const auto serialized = serializeProject(document.value());
    ASSERT_TRUE(serialized);
    const auto loaded = deserializeProject(serialized.value());
    ASSERT_TRUE(loaded) << loaded.error().format();

    EXPECT_EQ(loaded.value().document, document.value());
}

TEST(ProjectSerializationTest, OutputIsDeterministic)
{
    const ProjectDocument project = makeRichProject();

    const auto first = serializeProject(project);
    const auto second = serializeProject(project);
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);

    EXPECT_EQ(first.value(), second.value());

    const auto reloaded = deserializeProject(first.value());
    ASSERT_TRUE(reloaded);

    const auto third = serializeProject(reloaded.value().document);
    ASSERT_TRUE(third);

    EXPECT_EQ(third.value(), first.value());
}

TEST(ProjectSerializationTest, OutputEndsWithSingleNewline)
{
    const std::string json = richJson();

    ASSERT_FALSE(json.empty());
    EXPECT_EQ(json.back(), '\n');

    if (json.size() >= 2)
    {
        EXPECT_NE(json[json.size() - 2], '\n');
    }
}

TEST(ProjectSerializationTest, PreservesIdentitiesTimingAndPaths)
{
    const ProjectDocument project = makeRichProject();

    const auto serialized = serializeProject(project);
    ASSERT_TRUE(serialized);
    const auto loaded = deserializeProject(serialized.value());
    ASSERT_TRUE(loaded);
    const ProjectDocument &restored = loaded.value().document;

    EXPECT_EQ(restored.id(), project.id());

    ASSERT_EQ(restored.sequences().size(), project.sequences().size());

    for (std::size_t index = 0; index < project.sequences().size(); ++index)
    {
        EXPECT_EQ(restored.sequences()[index].id(),
                  project.sequences()[index].id());
        EXPECT_EQ(restored.sequences()[index].tracks().size(),
                  project.sequences()[index].tracks().size());
    }

    const Sequence *sequence =
        restored.findSequence(project.sequences().front().id());
    ASSERT_NE(sequence, nullptr);

    for (const Track &track : sequence->tracks())
    {
        for (const Clip &clip : track.clips())
        {
            EXPECT_TRUE(clip.mediaId().isValid());
            EXPECT_FALSE(clip.sourceRange().duration().isNegative());
        }
    }

    ASSERT_FALSE(restored.mediaCatalog().sources().empty());
    ASSERT_FALSE(project.mediaCatalog().sources().empty());

    const auto &originalSource = project.mediaCatalog().sources().front();
    const auto &restoredSource = restored.mediaCatalog().sources().front();

    EXPECT_EQ(restoredSource.id(), originalSource.id());
    EXPECT_EQ(restoredSource.location().originalPath(),
              originalSource.location().originalPath());
    EXPECT_EQ(restoredSource.location().currentPath(),
              originalSource.location().currentPath());
    EXPECT_EQ(restoredSource.location().availability(),
              originalSource.location().availability());

    ASSERT_EQ(restoredSource.streams().size(),
              originalSource.streams().size());
    ASSERT_EQ(originalSource.streams().size(), 2u);

    ASSERT_TRUE(restoredSource.streams()[0].video.has_value());
    ASSERT_TRUE(originalSource.streams()[0].video.has_value());
    EXPECT_EQ(restoredSource.streams()[0].video->timebase,
              originalSource.streams()[0].video->timebase);

    ASSERT_TRUE(restoredSource.streams()[0].video->nominalFrameRate
                    .has_value());
    ASSERT_TRUE(restoredSource.streams()[0].video->nominalFrameRate
                    .has_value());
    EXPECT_EQ(restoredSource.streams()[0].video->nominalFrameRate,
              originalSource.streams()[0].video->nominalFrameRate);

    ASSERT_TRUE(restoredSource.streams()[1].audio.has_value());
    ASSERT_TRUE(originalSource.streams()[1].audio.has_value());
    EXPECT_EQ(restoredSource.streams()[1].audio->sampleCount,
              originalSource.streams()[1].audio->sampleCount);
}

TEST(ProjectSerializationTest, MissingMediaLoadsWithWarning)
{
    ProjectDocument project = makeRichProject();
    const auto &source = project.mediaCatalog().sources().front();

    ASSERT_TRUE(project.mediaCatalog().setSourceAvailability(
        source.id(), media::MediaAvailability::Missing));

    const auto serialized = serializeProject(project);
    ASSERT_TRUE(serialized) << serialized.error().format();

    const auto loaded = deserializeProject(serialized.value());
    ASSERT_TRUE(loaded) << loaded.error().format();

    EXPECT_FALSE(loaded.value().validation.hasErrors());
    EXPECT_TRUE(loaded.value().validation.hasWarnings());
    EXPECT_TRUE(loaded.value().validation.contains(
        ValidationCode::MediaFileMissing));
}

TEST(ProjectSerializationTest, RejectsInvalidDocument)
{
    const ProjectDocument invalid;
    ASSERT_FALSE(invalid.isValid());

    const auto serialized = serializeProject(invalid);
    ASSERT_FALSE(serialized);
    EXPECT_EQ(serialized.error().code(),
              core::errors::ErrorCode::InvalidProject);
}

TEST(ProjectSerializationTest, RejectsMalformedJson)
{
    const auto loaded = deserializeProject("{ this is not json");
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, RejectsEmptyInput)
{
    const auto loaded = deserializeProject(std::string_view{});
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, RejectsDuplicateObjectKeys)
{
    const auto loaded = deserializeProject(
        "{\"format\":\"keymist-project\",\"format\":\"keymist-project\"}");
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, RejectsNonObjectRoot)
{
    const auto loaded = deserializeProject("[]");
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, RejectsUnknownTopLevelField)
{
    std::string json = richJson();
    json.insert(1, "\"futureField\":1,");

    const auto loaded = deserializeProject(json);
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, RejectsWrongFormatName)
{
    std::string json = richJson();
    const std::size_t value = json.find("\"keymist-project\"");
    ASSERT_NE(value, std::string::npos);
    json = replaceAt(std::move(json), value,
                     std::string("\"keymist-project\"").size(),
                     "\"not-a-keymist-project\"");

    const auto loaded = deserializeProject(json);
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, RejectsMissingRequiredSections)
{
    const auto loaded = deserializeProject(
        "{\"format\":\"keymist-project\",\"formatVersion\":\"1.0.0\"}");
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, AcceptsPatchVersion)
{
    const auto loaded =
        deserializeProject(withFormatVersion(richJson(), "1.0.7"));
    ASSERT_TRUE(loaded) << loaded.error().format();
}

TEST(ProjectSerializationTest, RejectsNewerMinorVersion)
{
    const auto loaded =
        deserializeProject(withFormatVersion(richJson(), "1.1.0"));
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileUnsupportedVersion);
}

TEST(ProjectSerializationTest, RejectsNewerMajorVersion)
{
    const auto loaded =
        deserializeProject(withFormatVersion(richJson(), "2.0.0"));
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileUnsupportedVersion);
}

TEST(ProjectSerializationTest, RejectsOlderMajorVersion)
{
    const auto loaded =
        deserializeProject(withFormatVersion(richJson(), "0.9.0"));
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileUnsupportedVersion);
}

TEST(ProjectSerializationTest, EnforcesNestingDepthLimit)
{
    std::string json(static_cast<std::size_t>(kMaxJsonNestingDepth) + 8, '[');
    json.append(static_cast<std::size_t>(kMaxJsonNestingDepth) + 8, ']');

    const auto loaded = deserializeProject(json);
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, EnforcesStringLengthLimit)
{
    std::string json = "{\"format\":\"";
    json.append(kMaxJsonStringBytes + 1, 'a');
    json += "\"}";

    const auto loaded = deserializeProject(json);
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, RejectsInvalidUtf8)
{
    std::string json =
        "{\"format\":\"keymist-project\",\"formatVersion\":\"1.0.0\","
        "\"project\":\"";
    json.push_back(static_cast<char>(0xFF));
    json += "\"}";

    const auto loaded = deserializeProject(json);
    ASSERT_FALSE(loaded);
    EXPECT_EQ(loaded.error().code(),
              core::errors::ErrorCode::ProjectFileInvalid);
}

TEST(ProjectSerializationTest, RoundTripIsIndependentOfPlatformNewlines)
{
    const std::string json = richJson();

    EXPECT_EQ(json.find("\r\n"), std::string::npos);
    EXPECT_EQ(json.find('\r'), std::string::npos);
}

} // namespace
} // namespace keymist::project_io
