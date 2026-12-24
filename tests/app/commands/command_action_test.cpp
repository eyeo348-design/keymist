#include "keymist/commands/CommandRegistry.h"
#include "keymist/core/logging/LogConfig.h"
#include "keymist/core/logging/Logger.h"
#include "keymist/ui/CommandAction.h"
#include "keymist/ui/MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QKeyCombination>
#include <QKeySequence>
#include <QString>

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace
{

using keymist::commands::CommandAvailability;
using keymist::commands::CommandCategory;
using keymist::commands::CommandContext;
using keymist::commands::CommandDefinition;
using keymist::commands::CommandId;
using keymist::commands::CommandMetadata;
using keymist::commands::CommandRegistry;
using keymist::commands::Key;
using keymist::commands::KeyModifier;
using keymist::commands::Shortcut;
using keymist::commands::ShortcutScope;
using keymist::core::errors::ErrorCode;
using keymist::core::errors::Result;
using keymist::core::errors::makeError;
using keymist::core::logging::LogConfig;
using keymist::core::logging::Logger;
using keymist::ui::CommandAction;
using keymist::ui::MainWindow;

CommandId parseId(std::string_view text)
{
    auto parsed = CommandId::parse(text);
    if (!parsed)
    {
        throw std::runtime_error("test command identifier was unexpectedly invalid");
    }

    return std::move(parsed).value();
}

CommandMetadata makeMetadata(const CommandId &id, std::string name,
                             std::string description,
                             std::optional<Shortcut> shortcut = std::nullopt,
                             bool checkable = false,
                             ShortcutScope scope = ShortcutScope::Application,
                             CommandContext requiredContext =
                                 CommandContext::application())
{
    return CommandMetadata{id,
                           std::move(name),
                           std::move(description),
                           CommandCategory::Application,
                           std::nullopt,
                           shortcut,
                           scope,
                           requiredContext,
                           checkable};
}

class CommandActionTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        LogConfig config;
        config.consoleEnabled = false;
        config.fileEnabled = false;
        config.colorsEnabled = false;
        (void)Logger::instance().initialize(config);
    }

    void TearDown() override
    {
        Logger::instance().shutdown();
    }
};

TEST_F(CommandActionTests, ReflectsRegistryMetadataAvailabilityAndCheckState)
{
    CommandRegistry registry;
    const CommandId id = parseId("ui.test.action");

    bool commandAvailable = true;
    bool commandChecked = true;

    const Shortcut shortcut{Key::K,
                            KeyModifier::Control | KeyModifier::Shift};

    CommandDefinition definition{
        makeMetadata(id, "Test Action", "Runs the test action.", shortcut,
                     true),
        [&commandAvailable, &commandChecked](const CommandContext &) {
            if (!commandAvailable)
            {
                return CommandAvailability::unavailable("Not available now");
            }

            return CommandAvailability{true, commandChecked, {}};
        },
        []() { return Result<void>::success(); },
    };

    ASSERT_TRUE(registry.registerCommand(std::move(definition)));

    CommandAction action(registry, id, CommandContext::application());

    EXPECT_EQ(action.commandId(), id);
    EXPECT_EQ(action.text(), QStringLiteral("Test Action"));
    EXPECT_EQ(action.toolTip(), QStringLiteral("Runs the test action."));
    EXPECT_EQ(action.statusTip(), QStringLiteral("Runs the test action."));
    EXPECT_TRUE(action.isCheckable());
    EXPECT_TRUE(action.isEnabled());
    EXPECT_TRUE(action.isChecked());

    // Core modifiers are physical keys. Qt's modifier names are swapped on
    // macOS: Qt::ControlModifier is the Command key and Qt::MetaModifier is the
    // physical Control key, so core Control maps to Qt::MetaModifier there.
#if defined(Q_OS_MACOS)
    const Qt::KeyboardModifiers primaryModifier = Qt::MetaModifier;
#else
    const Qt::KeyboardModifiers primaryModifier = Qt::ControlModifier;
#endif
    const QKeySequence expectedShortcut(
        QKeyCombination(primaryModifier | Qt::ShiftModifier, Qt::Key_K));
    EXPECT_EQ(action.shortcut(), expectedShortcut);
    EXPECT_EQ(action.shortcutContext(), Qt::ApplicationShortcut);

    commandAvailable = false;
    commandChecked = true;
    action.refresh();

    EXPECT_FALSE(action.isEnabled());
    EXPECT_FALSE(action.isChecked());
    EXPECT_TRUE(action.toolTip().contains(QStringLiteral("Runs the test action.")));
    EXPECT_TRUE(action.toolTip().contains(QStringLiteral("Not available now")));
    EXPECT_EQ(action.statusTip(), QStringLiteral("Not available now"));

    commandAvailable = true;
    commandChecked = false;
    action.setContext(CommandContext::none());

    EXPECT_FALSE(action.isEnabled());
    EXPECT_FALSE(action.isChecked());

    action.setContext(CommandContext::application());

    EXPECT_TRUE(action.isEnabled());
    EXPECT_FALSE(action.isChecked());

    commandChecked = true;
    action.refresh();
    EXPECT_TRUE(action.isEnabled());
    EXPECT_TRUE(action.isChecked());
}

TEST_F(CommandActionTests, TriggersRegistryHandlerAndRefreshesAfterExecution)
{
    CommandRegistry registry;
    const CommandId id = parseId("ui.test.toggle");

    bool available = true;
    int calls = 0;

    CommandDefinition definition{
        makeMetadata(id, "Toggle", "Toggles test state.", std::nullopt, true),
        [&available, &calls](const CommandContext &) {
            if (!available)
            {
                return CommandAvailability::unavailable("Already toggled");
            }

            return CommandAvailability{true, true, {}};
        },
        [&available, &calls]() {
            ++calls;
            available = false;
            return Result<void>::success();
        },
    };

    ASSERT_TRUE(registry.registerCommand(std::move(definition)));

    CommandAction action(registry, id, CommandContext::application());
    ASSERT_TRUE(action.isEnabled());
    ASSERT_TRUE(action.isChecked());

    action.trigger();

    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(action.isEnabled());
    EXPECT_FALSE(action.isChecked());

    // The disabled action does not dispatch a second time.
    action.trigger();
    EXPECT_EQ(calls, 1);
}

TEST_F(CommandActionTests, ReportsHandlerFailureWithoutChangingItToSuccess)
{
    CommandRegistry registry;
    const CommandId id = parseId("ui.test.failure");

    int calls = 0;

    CommandDefinition definition{
        makeMetadata(id, "Fail", "Always fails.", std::nullopt, true),
        [](const CommandContext &) {
            return CommandAvailability{true, false, {}};
        },
        [&calls]() {
            ++calls;
            return Result<void>::failure(
                makeError(ErrorCode::ResourceUnavailable,
                          "The action target is unavailable"));
        },
    };

    ASSERT_TRUE(registry.registerCommand(std::move(definition)));

    CommandAction action(registry, id, CommandContext::application());
    ASSERT_TRUE(action.isEnabled());
    ASSERT_FALSE(action.isChecked());

    action.trigger();

    EXPECT_EQ(calls, 1);
    EXPECT_TRUE(action.isEnabled());
    EXPECT_FALSE(action.isChecked());
}

TEST_F(CommandActionTests, HandlesRegistryShutdownDuringExecution)
{
    CommandRegistry registry;
    const CommandId id = parseId("ui.test.shutdown");

    CommandDefinition definition{
        makeMetadata(id, "Shut down", "Closes the registry."),
        [](const CommandContext &) {
            return CommandAvailability::available();
        },
        [&registry]() {
            registry.shutdown();
            return Result<void>::success();
        },
    };

    ASSERT_TRUE(registry.registerCommand(std::move(definition)));

    CommandAction action(registry, id, CommandContext::application());
    ASSERT_TRUE(action.isEnabled());

    action.trigger();

    EXPECT_TRUE(registry.isShutdown());
    EXPECT_FALSE(action.isEnabled());
    EXPECT_FALSE(action.isChecked());
    EXPECT_TRUE(action.shortcut().isEmpty());
}

TEST_F(CommandActionTests, MainWindowRefreshesOnlyTargetedCommandActions)
{
    CommandRegistry registry;
    const CommandId firstId = parseId("ui.test.window.first");
    const CommandId secondId = parseId("ui.test.window.second");

    bool firstAvailable = true;
    bool secondAvailable = true;

    CommandDefinition first{
        makeMetadata(firstId, "First", "First window command."),
        [&firstAvailable](const CommandContext &) {
            return firstAvailable
                       ? CommandAvailability::available()
                       : CommandAvailability::unavailable("First unavailable");
        },
        []() { return Result<void>::success(); },
    };
    CommandDefinition second{
        makeMetadata(secondId, "Second", "Second window command."),
        [&secondAvailable](const CommandContext &) {
            return secondAvailable
                       ? CommandAvailability::available()
                       : CommandAvailability::unavailable("Second unavailable");
        },
        []() { return Result<void>::success(); },
    };

    ASSERT_TRUE(registry.registerCommand(std::move(first)));
    ASSERT_TRUE(registry.registerCommand(std::move(second)));

    MainWindow window(registry, CommandContext::application());
    CommandAction *firstAction = window.addFileCommand(firstId);
    window.addFileSeparator();
    CommandAction *secondAction = window.addFileCommand(secondId);

    ASSERT_NE(firstAction, nullptr);
    ASSERT_NE(secondAction, nullptr);
    EXPECT_EQ(firstAction->parent(), &window);
    EXPECT_EQ(secondAction->parent(), &window);
    EXPECT_TRUE(firstAction->isEnabled());
    EXPECT_TRUE(secondAction->isEnabled());

    firstAvailable = false;
    window.refreshCommand(firstId);

    EXPECT_FALSE(firstAction->isEnabled());
    EXPECT_TRUE(secondAction->isEnabled());

    secondAvailable = false;
    window.refreshCommand(secondId);

    EXPECT_FALSE(firstAction->isEnabled());
    EXPECT_FALSE(secondAction->isEnabled());
}

} // namespace

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);

    // CTest/GoogleTest discovery runs this executable with --gtest_list_tests
    // at build time, before any test environment property is applied. Avoid
    // creating a QApplication in that mode so discovery stays headless even
    // when no platform plugin or display is available.
    for (int index = 1; index < argc; ++index)
    {
        if (std::string_view(argv[index]) == "--gtest_list_tests")
        {
            return RUN_ALL_TESTS();
        }
    }

    QApplication application(argc, argv);
    return RUN_ALL_TESTS();
}
