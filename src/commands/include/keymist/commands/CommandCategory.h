#pragma once

#include <string_view>

namespace keymist::commands
{

// User-facing command groups. Only categories used by real commands are added.
enum class CommandCategory : int
{
    Application = 0,
};

constexpr std::string_view toString(CommandCategory category) noexcept
{
    switch (category)
    {
    case CommandCategory::Application:
        return "Application";
    }

    return "UnknownCommandCategory";
}

constexpr bool isKnownCommandCategory(CommandCategory category) noexcept
{
    switch (category)
    {
    case CommandCategory::Application:
        return true;
    }

    return false;
}

} // namespace keymist::commands
