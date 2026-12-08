#include "keymist/project/ProjectMetadata.h"

#include "keymist/core/errors/ErrorCode.h"
#include "keymist/project/ProjectTypes.h"

#include <gtest/gtest.h>

#include <chrono>
#include <string>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::Version;
using keymist::project::kProjectFormatVersion;
using keymist::project::ProjectMetadata;
using keymist::project::WallClockTime;

WallClockTime at(std::int64_t seconds)
{
    return WallClockTime(std::chrono::seconds(seconds));
}

TEST(ProjectMetadata, CreateSetsFormatAndTimestamps)
{
    const auto metadata =
        ProjectMetadata::create("My Project", at(100), Version{0, 1, 0});

    ASSERT_TRUE(metadata);
    EXPECT_EQ(metadata.value().name(), "My Project");
    EXPECT_EQ(metadata.value().createdAt(), at(100));
    EXPECT_EQ(metadata.value().modifiedAt(), at(100));
    EXPECT_EQ(metadata.value().applicationVersion(), Version(0, 1, 0));
    EXPECT_EQ(metadata.value().formatVersion(), kProjectFormatVersion);
    EXPECT_TRUE(metadata.value().isValid());
}

TEST(ProjectMetadata, RejectsInvalidInputs)
{
    EXPECT_FALSE(
        ProjectMetadata::create("", at(0), Version{0, 1, 0}).hasValue());

    EXPECT_FALSE(
        ProjectMetadata::create("Name", at(10), at(5), Version{0, 1, 0},
                                kProjectFormatVersion)
            .hasValue());

    EXPECT_FALSE(
        ProjectMetadata::create("Name", at(0), at(0), Version{0, 1, 0},
                                Version{0, 5, 0})
            .hasValue());
}

TEST(ProjectMetadata, UpdateMethodsReturnNewValues)
{
    const auto metadata =
        ProjectMetadata::create("Original", at(10), Version{0, 1, 0});
    ASSERT_TRUE(metadata);

    const auto renamed = metadata.value().withName("Renamed");
    ASSERT_TRUE(renamed);
    EXPECT_EQ(renamed.value().name(), "Renamed");
    EXPECT_EQ(metadata.value().name(), "Original");

    const auto touched = metadata.value().withModifiedAt(at(20));
    ASSERT_TRUE(touched);
    EXPECT_EQ(touched.value().modifiedAt(), at(20));
    EXPECT_EQ(metadata.value().modifiedAt(), at(10));

    EXPECT_FALSE(metadata.value().withName("").hasValue());
    EXPECT_FALSE(metadata.value().withModifiedAt(at(5)).hasValue());

    const auto described = metadata.value().withDescription("Description");
    EXPECT_EQ(described.description(), "Description");

    const auto authored = metadata.value().withAuthor("Author");
    EXPECT_EQ(authored.author(), "Author");
}

TEST(ProjectMetadata, DefaultIsInvalid)
{
    const ProjectMetadata metadata;
    EXPECT_FALSE(metadata.isValid());
    EXPECT_TRUE(metadata.name().empty());
}

TEST(ProjectMetadata, InvalidNameUsesInvalidArgument)
{
    const auto result = ProjectMetadata::create("", at(0), Version{0, 1, 0});
    ASSERT_TRUE(result.hasError());
    EXPECT_EQ(result.error().code(), ErrorCode::InvalidArgument);
    EXPECT_TRUE(result.error().hasModule());
}

} // namespace
