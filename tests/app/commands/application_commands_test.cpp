#include "application/ApplicationCommands.h"

#include "keymist/commands/CommandRegistry.h"
#include "keymist/commands/CommandShortcut.h"
#include "keymist/core/errors/Error.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace
{

using keymist::app::commands::ApplicationCommandHost;
using keymist::app::commands::exitCommandId;
using keymist::app::commands::openSettingsCommandId;
using keymist::app::commands::registerApplicationCommands;
using keymist::commands::CommandCategory;
using keymist::commands::CommandContext;
using keymist::commands::CommandRegistry;
using keymist::commands::StandardShortcut;
using keymist::commands::standardShortcut;
using keymist::core::errors::ErrorCode;
using keymist::core::errors::Result;
using keymist::core::errors::makeError;

class FakeApplicationHost final : public ApplicationCommandHost
{
public:
    bool settingsAvailable = true;
    int openSettingsCalls = 0;
    int exitCalls = 0;
    bool throwFromOpenSettings = false;
    bool throwFromExit = false;
    Result<void> openSettingsResult = Result<void>::success();
    Result<void> exitResult = Result<void>::success();

    [[nodiscard]] bool isSettingsAvailable() const noexcept override
    {
        return settingsAvailable;
    }

    [[nodiscard]] Result<void> openSettings() override
    {
        ++openSettingsCalls;

        if (throwFromOpenSettings)
        {
            throw std::runtime_error("settings host failed");
        }

        return openSettingsResult;
    }

    [[nodiscard]] Result<void> exitApplication() override
    {
        ++exitCalls;

        if (throwFromExit)
        {
            throw std::runtime_error("exit host failed");
        }

        return exitResult;
    }
};

TEST(ApplicationCommandsTests,
     RegistersRealApplicationCommandsWithMetadataAndPlatformDefaults)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    EXPECT_TRUE(registry.contains(openSettingsCommandId()));
    EXPECT_TRUE(registry.contains(exitCommandId()));
    EXPECT_EQ(registry.commandIds().size(), std::size_t{2});
    EXPECT_EQ(openSettingsCommandId().value(), "application.settings.open");
    EXPECT_EQ(exitCommandId().value(), "application.exit");

    const auto settings = registry.metadata(openSettingsCommandId());
    ASSERT_TRUE(settings);
    EXPECT_EQ(settings.value().name, "Settings...");
    EXPECT_FALSE(settings.value().description.empty());
    EXPECT_EQ(settings.value().category, CommandCategory::Application);
    EXPECT_EQ(settings.value().requiredContext, CommandContext::application());
    EXPECT_FALSE(settings.value().checkable);

    const auto exit = registry.metadata(exitCommandId());
    ASSERT_TRUE(exit);
    EXPECT_EQ(exit.value().name, "Exit");
    EXPECT_FALSE(exit.value().description.empty());
    EXPECT_EQ(exit.value().category, CommandCategory::Application);
    EXPECT_EQ(exit.value().requiredContext, CommandContext::application());
    EXPECT_FALSE(exit.value().checkable);

    EXPECT_EQ(registry.shortcutFor(openSettingsCommandId()),
              standardShortcut(StandardShortcut::Preferences));
    EXPECT_EQ(registry.shortcutFor(exitCommandId()),
              standardShortcut(StandardShortcut::Quit));
}

TEST(ApplicationCommandsTests, SettingsCommandInvokesRealHostOperation)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));
    ASSERT_TRUE(registry.availability(openSettingsCommandId(),
                                      CommandContext::application())
                    .value()
                    .isAvailable);

    const auto first =
        registry.execute(openSettingsCommandId(), CommandContext::application());
    ASSERT_TRUE(first);
    EXPECT_EQ(host.openSettingsCalls, 1);
    EXPECT_EQ(host.exitCalls, 0);

    const auto second =
        registry.execute(openSettingsCommandId(), CommandContext::application());
    ASSERT_TRUE(second);
    EXPECT_EQ(host.openSettingsCalls, 2);

    // There is one registered handler shared by every invocation path.
    EXPECT_EQ(registry.findShortcut(
                  standardShortcut(StandardShortcut::Preferences)),
              openSettingsCommandId());
}

TEST(ApplicationCommandsTests, UnavailableSettingsRejectsDirectInvocation)
{
    CommandRegistry registry;
    FakeApplicationHost host;
    host.settingsAvailable = false;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto availability = registry.availability(
        openSettingsCommandId(), CommandContext::application());
    ASSERT_TRUE(availability);
    EXPECT_FALSE(availability.value().isAvailable);
    EXPECT_FALSE(availability.value().reason.empty());

    const auto rejected =
        registry.execute(openSettingsCommandId(), CommandContext::application());
    ASSERT_FALSE(rejected);
    EXPECT_EQ(rejected.error().code(), ErrorCode::CommandUnavailable);
    EXPECT_EQ(host.openSettingsCalls, 0);

    // Exit is independent and remains executable.
    const auto exitResult =
        registry.execute(exitCommandId(), CommandContext::application());
    ASSERT_TRUE(exitResult);
    EXPECT_EQ(host.exitCalls, 1);
}

TEST(ApplicationCommandsTests, ExitCommandInvokesRealHostOperation)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto result =
        registry.execute(exitCommandId(), CommandContext::application());
    ASSERT_TRUE(result);
    EXPECT_EQ(host.exitCalls, 1);
    EXPECT_EQ(host.openSettingsCalls, 0);
    EXPECT_EQ(registry.findShortcut(standardShortcut(StandardShortcut::Quit)),
              exitCommandId());
}

TEST(ApplicationCommandsTests, InvalidContextRejectsCommandsBeforeHostIsCalled)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto settings =
        registry.execute(openSettingsCommandId(), CommandContext::none());
    ASSERT_FALSE(settings);
    EXPECT_EQ(settings.error().code(), ErrorCode::CommandInvalidContext);

    const auto exit =
        registry.execute(exitCommandId(), CommandContext::none());
    ASSERT_FALSE(exit);
    EXPECT_EQ(exit.error().code(), ErrorCode::CommandInvalidContext);

    EXPECT_EQ(host.openSettingsCalls, 0);
    EXPECT_EQ(host.exitCalls, 0);
}

TEST(ApplicationCommandsTests, HostFailuresAndExceptionsAreNeverReportedAsSuccess)
{
    CommandRegistry registry;
    FakeApplicationHost host;
    host.openSettingsResult = Result<void>::failure(
        makeError(ErrorCode::ResourceUnavailable, "Settings storage unavailable"));
    host.exitResult = Result<void>::failure(
        makeError(ErrorCode::OperationCancelled, "Close was cancelled"));

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto settings =
        registry.execute(openSettingsCommandId(), CommandContext::application());
    ASSERT_FALSE(settings);
    EXPECT_EQ(settings.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_EQ(settings.error().message(), "Settings storage unavailable");
    EXPECT_EQ(host.openSettingsCalls, 1);

    const auto exit =
        registry.execute(exitCommandId(), CommandContext::application());
    ASSERT_FALSE(exit);
    EXPECT_EQ(exit.error().code(), ErrorCode::OperationCancelled);
    EXPECT_EQ(host.exitCalls, 1);

    host.throwFromOpenSettings = true;
    const auto thrownSettings =
        registry.execute(openSettingsCommandId(), CommandContext::application());
    ASSERT_FALSE(thrownSettings);
    EXPECT_EQ(thrownSettings.error().code(), ErrorCode::InternalFailure);
    EXPECT_EQ(host.openSettingsCalls, 2);
}

TEST(ApplicationCommandsTests, DuplicateRegistrationLeavesOriginalHandlersActive)
{
    CommandRegistry registry;
    FakeApplicationHost firstHost;
    FakeApplicationHost secondHost;

    ASSERT_TRUE(registerApplicationCommands(registry, firstHost));

    const auto duplicate = registerApplicationCommands(registry, secondHost);
    ASSERT_FALSE(duplicate);
    EXPECT_EQ(duplicate.error().code(), ErrorCode::CommandAlreadyRegistered);
    EXPECT_EQ(secondHost.openSettingsCalls, 0);
    EXPECT_EQ(secondHost.exitCalls, 0);

    ASSERT_TRUE(registry.execute(openSettingsCommandId(),
                                 CommandContext::application()));
    ASSERT_TRUE(
        registry.execute(exitCommandId(), CommandContext::application()));
    EXPECT_EQ(firstHost.openSettingsCalls, 1);
    EXPECT_EQ(firstHost.exitCalls, 1);
    EXPECT_EQ(secondHost.openSettingsCalls, 0);
    EXPECT_EQ(secondHost.exitCalls, 0);
}

} // namespace
