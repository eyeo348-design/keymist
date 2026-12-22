#include "keymist/commands/CommandId.h"

#include "keymist/core/errors/Error.h"

#include <string>
#include <utility>

namespace keymist::commands
{

namespace
{

core::errors::Result<CommandId> invalidId(std::string_view reason,
                                          std::string_view text)
{
    return core::errors::Result<CommandId>::failure(
        core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                core::errors::ErrorCategory::Command,
                                "Invalid command identifier")
            .withModule("commands")
            .withDetail(std::string(reason) + ": '" + std::string(text) + "'"));
}

bool isLowerLetter(char character) noexcept
{
    return character >= 'a' && character <= 'z';
}

bool isDigit(char character) noexcept
{
    return character >= '0' && character <= '9';
}

} // namespace

core::errors::Result<CommandId> CommandId::parse(std::string_view text)
{
    if (text.empty())
    {
        return invalidId("the identifier is empty", text);
    }

    if (text.size() > kMaxCommandIdLength)
    {
        return invalidId("the identifier is longer than 128 bytes", text);
    }

    bool atSegmentStart = true;

    for (const char character : text)
    {
        if (character == '.')
        {
            if (atSegmentStart)
            {
                return invalidId(
                    "segments must not be empty, leading, or trailing", text);
            }

            atSegmentStart = true;
            continue;
        }

        if (atSegmentStart)
        {
            if (!isLowerLetter(character))
            {
                return invalidId(
                    "each segment must start with a lowercase letter", text);
            }

            atSegmentStart = false;
            continue;
        }

        if (!isLowerLetter(character) && !isDigit(character) &&
            character != '_' && character != '-')
        {
            return invalidId(
                "only lowercase letters, digits, '.', '_', and '-' are allowed",
                text);
        }
    }

    if (atSegmentStart)
    {
        return invalidId("the identifier must not end with a separator", text);
    }

    return core::errors::Result<CommandId>::success(
        CommandId(std::string(text)));
}

CommandId::CommandId(std::string value) noexcept : value_(std::move(value))
{
}

} // namespace keymist::commands
