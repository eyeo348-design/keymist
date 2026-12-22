#include "keymist/commands/CommandId.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{

using keymist::commands::CommandId;
using keymist::commands::kMaxCommandIdLength;
using keymist::core::errors::ErrorCategory;
using keymist::core::errors::ErrorCode;

static_assert(!std::is_default_constructible_v<CommandId>);
static_assert(!std::is_constructible_v<CommandId, std::string_view>);
static_assert(!std::is_convertible_v<std::string, CommandId>);

CommandId parseValid(std::string_view text)
{
    auto parsed = CommandId::parse(text);
    if (!parsed)
    {
        throw std::runtime_error("test identifier was unexpectedly invalid");
    }

    return std::move(parsed).value();
}

TEST(CommandIdTests, ParsesStableDotSeparatedIdentifiers)
{
    const std::vector<std::string_view> valid = {
        "a",
        "application.exit",
        "application.settings.open",
        "timeline.track_1.clip-add",
        "a1.b2-c3_d4",
    };

    for (const std::string_view text : valid)
    {
        const auto parsed = CommandId::parse(text);
        ASSERT_TRUE(parsed) << text;
        EXPECT_EQ(parsed.value().value(), text);
    }
}

TEST(CommandIdTests, RejectsInvalidIdentifiersWithStructuredErrors)
{
    const std::string tooLong(kMaxCommandIdLength + 1, 'a');

    const std::vector<std::string> invalid = {
        "",
        ".",
        ".application",
        "application.",
        "application..exit",
        "Application.exit",
        "application.Exit",
        "application exit",
        "application/exit",
        "application:exit",
        "1application",
        "_application",
        "-application",
        "application.1exit",
        "application._exit",
        "application.-exit",
        "application.exit ",
        tooLong,
    };

    for (const std::string &text : invalid)
    {
        const auto parsed = CommandId::parse(text);
        ASSERT_FALSE(parsed) << text;
        EXPECT_EQ(parsed.error().code(), ErrorCode::InvalidArgument) << text;
        EXPECT_EQ(parsed.error().category(), ErrorCategory::Command) << text;
        EXPECT_EQ(std::string(parsed.error().module()), "commands") << text;
        EXPECT_TRUE(parsed.error().hasDetail()) << text;
    }
}

TEST(CommandIdTests, SupportsDeterministicComparisonAndHashing)
{
    const CommandId first = parseValid("application.exit");
    const CommandId second = parseValid("application.settings.open");
    const CommandId firstCopy = parseValid("application.exit");

    EXPECT_EQ(first, firstCopy);
    EXPECT_NE(first, second);
    EXPECT_TRUE(first < second);
    EXPECT_EQ(std::hash<CommandId>{}(first), std::hash<CommandId>{}(firstCopy));
}

} // namespace
