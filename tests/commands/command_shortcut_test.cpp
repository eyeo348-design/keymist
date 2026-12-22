#include "keymist/commands/CommandShortcut.h"

#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace
{

using keymist::commands::Key;
using keymist::commands::KeyModifier;
using keymist::commands::Platform;
using keymist::commands::Shortcut;
using keymist::commands::StandardShortcut;
using keymist::commands::formatShortcut;
using keymist::commands::hasModifier;
using keymist::commands::parseShortcut;
using keymist::commands::standardShortcut;
using keymist::core::errors::ErrorCategory;
using keymist::core::errors::ErrorCode;

TEST(CommandShortcutTests, ResolvesPlatformAwareStandardDefaults)
{
    const Shortcut windowsPreferences =
        standardShortcut(StandardShortcut::Preferences, Platform::Windows);
    const Shortcut linuxPreferences =
        standardShortcut(StandardShortcut::Preferences, Platform::Linux);
    const Shortcut macPreferences =
        standardShortcut(StandardShortcut::Preferences, Platform::MacOs);

    EXPECT_EQ(windowsPreferences, (Shortcut{Key::Comma, KeyModifier::Control}));
    EXPECT_EQ(linuxPreferences, (Shortcut{Key::Comma, KeyModifier::Control}));
    EXPECT_EQ(macPreferences, (Shortcut{Key::Comma, KeyModifier::Meta}));

    const Shortcut windowsQuit =
        standardShortcut(StandardShortcut::Quit, Platform::Windows);
    const Shortcut linuxQuit =
        standardShortcut(StandardShortcut::Quit, Platform::Linux);
    const Shortcut macQuit =
        standardShortcut(StandardShortcut::Quit, Platform::MacOs);

    EXPECT_EQ(windowsQuit, (Shortcut{Key::Q, KeyModifier::Control}));
    EXPECT_EQ(linuxQuit, (Shortcut{Key::Q, KeyModifier::Control}));
    EXPECT_EQ(macQuit, (Shortcut{Key::Q, KeyModifier::Meta}));
}

TEST(CommandShortcutTests, CombinesModifierFlags)
{
    const KeyModifier modifiers =
        KeyModifier::Control | KeyModifier::Shift | KeyModifier::Alt;

    EXPECT_TRUE(hasModifier(modifiers, KeyModifier::Control));
    EXPECT_TRUE(hasModifier(modifiers, KeyModifier::Shift));
    EXPECT_TRUE(hasModifier(modifiers, KeyModifier::Alt));
    EXPECT_FALSE(hasModifier(modifiers, KeyModifier::Meta));
    EXPECT_EQ(modifiers & KeyModifier::Shift, KeyModifier::Shift);
    EXPECT_EQ(modifiers & KeyModifier::Meta, KeyModifier::None);
}

TEST(CommandShortcutTests, DistinguishesValidAndInvalidShortcuts)
{
    EXPECT_FALSE(Shortcut{}.isValid());
    EXPECT_TRUE((Shortcut{Key::A, KeyModifier::None}.isValid()));
    EXPECT_TRUE((Shortcut{Key::Comma, KeyModifier::Control}.isValid()));
}

TEST(CommandShortcutTests, FormatsCanonicalTextInStableOrder)
{
    const Shortcut shortcut{Key::K, KeyModifier::Meta | KeyModifier::Shift |
                                      KeyModifier::Control | KeyModifier::Alt};

    EXPECT_EQ(formatShortcut(shortcut), "Ctrl+Alt+Shift+Meta+K");
    EXPECT_EQ(formatShortcut(Shortcut{}), "");
}

TEST(CommandShortcutTests, ParsesFormattedShortcutsAndAliases)
{
    const Shortcut original{Key::F5, KeyModifier::Control | KeyModifier::Shift};
    const std::string text = formatShortcut(original);

    ASSERT_EQ(text, "Ctrl+Shift+F5");

    const auto parsed = parseShortcut(text);
    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed.value(), original);

    const auto aliases = parseShortcut("control + command + q");
    ASSERT_TRUE(aliases);
    EXPECT_EQ(aliases.value(),
              (Shortcut{Key::Q, KeyModifier::Control | KeyModifier::Meta}));
}

TEST(CommandShortcutTests, RejectsMalformedShortcutText)
{
    const std::vector<std::string> invalid = {
        "",
        "+",
        "Ctrl+",
        "+K",
        "Ctrl++K",
        "Ctrl+Ctrl+K",
        "Ctrl",
        "K+L",
        "Ctrl+UnknownKey",
    };

    for (const std::string &text : invalid)
    {
        const auto parsed = parseShortcut(text);
        ASSERT_FALSE(parsed) << text;
        EXPECT_EQ(parsed.error().code(), ErrorCode::InvalidArgument) << text;
        EXPECT_EQ(parsed.error().category(), ErrorCategory::Command) << text;
        EXPECT_EQ(std::string(parsed.error().module()), "commands") << text;
    }
}

} // namespace
