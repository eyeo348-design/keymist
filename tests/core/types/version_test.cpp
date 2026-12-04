#include "keymist/core/types/Version.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string_view>

namespace
{

using keymist::core::errors::ErrorCode;
using keymist::core::types::Version;

TEST(VersionTests, DefaultsToZero)
{
    const Version version;

    EXPECT_EQ(version.major(), 0U);
    EXPECT_EQ(version.minor(), 0U);
    EXPECT_EQ(version.patch(), 0U);
}

TEST(VersionTests, StoresComponents)
{
    const Version version(1, 2, 3);

    EXPECT_EQ(version.major(), 1U);
    EXPECT_EQ(version.minor(), 2U);
    EXPECT_EQ(version.patch(), 3U);
}

TEST(VersionTests, ParsesCanonicalForm)
{
    const auto version = Version::parse("12.34.56");

    ASSERT_TRUE(version);
    EXPECT_EQ(version.value().major(), 12U);
    EXPECT_EQ(version.value().minor(), 34U);
    EXPECT_EQ(version.value().patch(), 56U);
}

TEST(VersionTests, ParsesMaximumComponents)
{
    const auto version = Version::parse("4294967295.4294967295.4294967295");

    ASSERT_TRUE(version);
    EXPECT_EQ(version.value().major(), UINT32_MAX);
    EXPECT_EQ(version.value().minor(), UINT32_MAX);
    EXPECT_EQ(version.value().patch(), UINT32_MAX);
}

TEST(VersionTests, FormatsCanonicalForm)
{
    EXPECT_EQ(Version(1, 2, 3).toString(), "1.2.3");
    EXPECT_EQ(Version().toString(), "0.0.0");
}

TEST(VersionTests, RejectsMalformedInput)
{
    const std::string_view invalid[] = {
        "",
        "1",
        "1.2",
        "1.2.3.4",
        "1..3",
        ".1.2",
        "1.2.",
        "a.2.3",
        "1.b.3",
        "1.2.c",
        "-1.2.3",
        "+1.2.3",
        "01.2.3",
        "1.02.3",
        "1.2.03",
        "1.2.-3",
        " 1.2.3",
        "1.2.3 ",
        "1.2.3\n",
    };

    for (const std::string_view text : invalid)
    {
        const auto version = Version::parse(text);
        EXPECT_FALSE(version) << "accepted: '" << text << "'";
    }
}

TEST(VersionTests, RejectsOutOfRangeComponents)
{
    const std::string_view invalid[] = {
        "4294967296.0.0",
        "0.4294967296.0",
        "0.0.4294967296",
        "99999999999999999999.0.0",
    };

    for (const std::string_view text : invalid)
    {
        const auto version = Version::parse(text);
        EXPECT_FALSE(version) << "accepted: '" << text << "'";
    }
}

TEST(VersionTests, ReportsInvalidArgument)
{
    const auto version = Version::parse("1.2");

    ASSERT_FALSE(version);
    EXPECT_EQ(version.error().code(), ErrorCode::InvalidArgument);
}

TEST(VersionTests, ComparesComponentsInOrder)
{
    EXPECT_EQ(Version(1, 2, 3), Version(1, 2, 3));
    EXPECT_LT(Version(1, 2, 3), Version(1, 2, 4));
    EXPECT_LT(Version(1, 2, 99), Version(1, 3, 0));
    EXPECT_LT(Version(1, 99, 99), Version(2, 0, 0));
    EXPECT_GT(Version(2, 0, 0), Version(1, 99, 99));
}

TEST(VersionTests, RoundTripsThroughText)
{
    const Version original(7, 8, 9);
    const auto parsed = Version::parse(original.toString());

    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed.value(), original);
}

} // namespace
