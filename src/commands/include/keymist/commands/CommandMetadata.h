#pragma once

#include "keymist/commands/CommandCategory.h"
#include "keymist/commands/CommandContext.h"
#include "keymist/commands/CommandId.h"
#include "keymist/commands/CommandShortcut.h"

#include <optional>
#include <string>

namespace keymist::commands
{

// Static description of one command.
//
// The identifier is the stable programmatic key. Name and description are
// presentation text for menus and future toolbars/search; they are not used for
// lookup. Icon is an optional resource/path string interpreted by the UI
// adapter; the command domain never loads it.
struct CommandMetadata
{
    CommandId id;
    std::string name;
    std::string description;
    CommandCategory category = CommandCategory::Application;
    std::optional<std::string> icon;
    std::optional<Shortcut> defaultShortcut;
    ShortcutScope shortcutScope = ShortcutScope::Application;
    CommandContext requiredContext = CommandContext::none();
    bool checkable = false;
};

} // namespace keymist::commands
