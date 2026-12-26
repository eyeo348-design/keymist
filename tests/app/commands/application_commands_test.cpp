#include "application/ApplicationCommands.h"

#include "keymist/commands/CommandRegistry.h"
#include "keymist/commands/CommandShortcut.h"
#include "keymist/core/errors/Error.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using keymist::app::commands::ApplicationCommandHost;
using keymist::app::commands::aboutCommandId;
using keymist::app::commands::closeProjectCommandId;
using keymist::app::commands::copyCommandId;
using keymist::app::commands::cutCommandId;
using keymist::app::commands::defaultWorkspaceCommandId;
using keymist::app::commands::deleteCommandId;
using keymist::app::commands::documentationCommandId;
using keymist::app::commands::duplicateCommandId;
using keymist::app::commands::exitCommandId;
using keymist::app::commands::keyboardShortcutsCommandId;
using keymist::app::commands::mediaLibraryPanelCommandId;
using keymist::app::commands::moveToolCommandId;
using keymist::app::commands::newProjectCommandId;
using keymist::app::commands::nextFrameCommandId;
using keymist::app::commands::openProjectCommandId;
using keymist::app::commands::openSettingsCommandId;
using keymist::app::commands::pasteCommandId;
using keymist::app::commands::playPauseCommandId;
using keymist::app::commands::previousFrameCommandId;
using keymist::app::commands::projectSettingsCommandId;
using keymist::app::commands::welcomeCommandId;
using keymist::app::commands::propertiesPanelCommandId;
using keymist::app::commands::redoCommandId;
using keymist::app::commands::registerApplicationCommands;
using keymist::app::commands::reportIssueCommandId;
using keymist::app::commands::resetWorkspaceCommandId;
using keymist::app::commands::resetZoomCommandId;
using keymist::app::commands::saveProjectAsCommandId;
using keymist::app::commands::saveProjectCommandId;
using keymist::app::commands::selectionToolCommandId;
using keymist::app::commands::splitToolCommandId;
using keymist::app::commands::stopPlaybackCommandId;
using keymist::app::commands::timelinePanelCommandId;
using keymist::app::commands::trimToolCommandId;
using keymist::app::commands::undoCommandId;
using keymist::app::commands::zoomInCommandId;
using keymist::app::commands::zoomOutCommandId;
using keymist::commands::CommandAvailability;
using keymist::commands::CommandCategory;
using keymist::commands::CommandContext;
using keymist::commands::CommandId;
using keymist::commands::CommandRegistry;
using keymist::commands::Key;
using keymist::commands::KeyModifier;
using keymist::commands::Shortcut;
using keymist::commands::StandardShortcut;
using keymist::commands::standardShortcut;
using keymist::core::errors::Error;
using keymist::core::errors::ErrorCode;
using keymist::core::errors::Result;
using keymist::core::errors::makeError;

Shortcut controlKey(Key key)
{
    return Shortcut{key, KeyModifier::Control};
}

Shortcut controlShiftKey(Key key)
{
    return Shortcut{key, KeyModifier::Control | KeyModifier::Shift};
}

class FakeApplicationHost final : public ApplicationCommandHost
{
public:
    bool settingsAvailable = true;
    bool workspaceAvailable = true;
    int openSettingsCalls = 0;
    int exitCalls = 0;
    int resetWorkspaceCalls = 0;
    int showAboutCalls = 0;
    int togglePanelCalls = 0;
    int newProjectCalls = 0;
    int openProjectCalls = 0;
    int showWelcomeCalls = 0;
    bool throwFromOpenSettings = false;
    bool throwFromExit = false;
    bool throwFromToggle = false;
    bool throwFromResetWorkspace = false;
    bool throwFromAbout = false;
    bool throwFromNewProject = false;
    bool throwFromOpenProject = false;
    bool throwFromShowWelcome = false;
    Result<void> openSettingsResult = Result<void>::success();
    Result<void> exitResult = Result<void>::success();
    Result<void> toggleResult = Result<void>::success();
    Result<void> resetWorkspaceResult = Result<void>::success();
    Result<void> aboutResult = Result<void>::success();
    Result<void> newProjectResult = Result<void>::success();
    Result<void> openProjectResult = Result<void>::success();
    Result<void> showWelcomeResult = Result<void>::success();
    std::filesystem::path lastOpenedProjectPath;
    std::map<std::string, bool, std::less<>> panelVisibility{
        {"media_library", true},
        {"properties", true},
        {"timeline", true},
    };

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

    [[nodiscard]] bool isWorkspaceAvailable() const noexcept override
    {
        return workspaceAvailable;
    }

    [[nodiscard]] bool
    isWorkspacePanelVisible(std::string_view panelId) const noexcept override
    {
        const auto match = panelVisibility.find(panelId);

        if (match == panelVisibility.end())
        {
            return false;
        }

        return match->second;
    }

    [[nodiscard]] Result<void>
    toggleWorkspacePanel(std::string_view panelId) override
    {
        ++togglePanelCalls;

        if (throwFromToggle)
        {
            throw std::runtime_error("toggle host failed");
        }

        const std::string key(panelId);
        auto match = panelVisibility.find(key);

        if (match == panelVisibility.end())
        {
            return Result<void>::failure(makeError(
                ErrorCode::InvalidArgument, "Unknown test workspace panel"));
        }

        match->second = !match->second;
        return toggleResult;
    }

    [[nodiscard]] Result<void> resetWorkspace() override
    {
        ++resetWorkspaceCalls;

        if (throwFromResetWorkspace)
        {
            throw std::runtime_error("reset host failed");
        }

        return resetWorkspaceResult;
    }

    [[nodiscard]] Result<void> showAbout() override
    {
        ++showAboutCalls;

        if (throwFromAbout)
        {
            throw std::runtime_error("about host failed");
        }

        return aboutResult;
    }

    [[nodiscard]] Result<void> newProject() override
    {
        ++newProjectCalls;

        if (throwFromNewProject)
        {
            throw std::runtime_error("new project host failed");
        }

        return newProjectResult;
    }

    [[nodiscard]] Result<void>
    openProject(const std::filesystem::path &path) override
    {
        ++openProjectCalls;
        lastOpenedProjectPath = path;

        if (throwFromOpenProject)
        {
            throw std::runtime_error("open project host failed");
        }

        return openProjectResult;
    }

    [[nodiscard]] Result<void> showWelcome() override
    {
        ++showWelcomeCalls;

        if (throwFromShowWelcome)
        {
            throw std::runtime_error("show welcome host failed");
        }

        return showWelcomeResult;
    }

    void resetCounters() noexcept
    {
        openSettingsCalls = 0;
        exitCalls = 0;
        resetWorkspaceCalls = 0;
        showAboutCalls = 0;
        togglePanelCalls = 0;
        newProjectCalls = 0;
        openProjectCalls = 0;
        showWelcomeCalls = 0;
        lastOpenedProjectPath = std::filesystem::path();
    }
};

TEST(ApplicationCommandsTests,
     RegistersCompleteCommandSetWithMetadataAndPlatformDefaults)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto &openSettings = registry.metadata(openSettingsCommandId());
    ASSERT_TRUE(openSettings);
    EXPECT_EQ(openSettings.value().name, "Preferences...");
    EXPECT_FALSE(openSettings.value().description.empty());
    EXPECT_EQ(openSettings.value().category, CommandCategory::Application);
    EXPECT_EQ(openSettings.value().requiredContext,
              CommandContext::application());
    EXPECT_FALSE(openSettings.value().checkable);

    const auto &exit = registry.metadata(exitCommandId());
    ASSERT_TRUE(exit);
    EXPECT_EQ(exit.value().name, "Exit");
    EXPECT_FALSE(exit.value().description.empty());
    EXPECT_EQ(exit.value().category, CommandCategory::Application);
    EXPECT_EQ(exit.value().requiredContext, CommandContext::application());
    EXPECT_FALSE(exit.value().checkable);

    EXPECT_EQ(openSettingsCommandId().value(), "application.settings.open");
    EXPECT_EQ(exitCommandId().value(), "application.exit");
    EXPECT_EQ(aboutCommandId().value(), "help.about");
    EXPECT_EQ(resetWorkspaceCommandId().value(), "view.workspace.reset");
    EXPECT_EQ(welcomeCommandId().value(), "application.welcome");
    EXPECT_TRUE(registry.contains(mediaLibraryPanelCommandId()));
    EXPECT_TRUE(registry.contains(propertiesPanelCommandId()));
    EXPECT_TRUE(registry.contains(timelinePanelCommandId()));
    EXPECT_EQ(registry.commandIds().size(), std::size_t{37});
}

TEST(ApplicationCommandsTests, AssignsRequiredAndStandardShortcuts)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const Shortcut newProjectShortcut{Key::N, KeyModifier::Control};
    const Shortcut openProjectShortcut{Key::O, KeyModifier::Control};
    const Shortcut saveShortcut{Key::S, KeyModifier::Control};
    const Shortcut saveAsShortcut{Key::S, KeyModifier::Control | KeyModifier::Shift};
    const Shortcut undoShortcut{Key::Z, KeyModifier::Control};
    const Shortcut redoShortcut{Key::Y, KeyModifier::Control};
    const Shortcut playPauseShortcut{Key::Space, KeyModifier::None};
    const Shortcut preferencesShortcut = standardShortcut(StandardShortcut::Preferences);
    const Shortcut quitShortcut = standardShortcut(StandardShortcut::Quit);

    ASSERT_TRUE(registry.shortcutFor(newProjectCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(newProjectCommandId()), newProjectShortcut);
    ASSERT_TRUE(registry.shortcutFor(openProjectCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(openProjectCommandId()), openProjectShortcut);
    ASSERT_TRUE(registry.shortcutFor(saveProjectCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(saveProjectCommandId()), saveShortcut);
    ASSERT_TRUE(registry.shortcutFor(saveProjectAsCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(saveProjectAsCommandId()), saveAsShortcut);
    ASSERT_TRUE(registry.shortcutFor(undoCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(undoCommandId()), undoShortcut);
    ASSERT_TRUE(registry.shortcutFor(redoCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(redoCommandId()), redoShortcut);
    ASSERT_TRUE(registry.shortcutFor(playPauseCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(playPauseCommandId()), playPauseShortcut);
    ASSERT_TRUE(registry.shortcutFor(openSettingsCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(openSettingsCommandId()), preferencesShortcut);
    ASSERT_TRUE(registry.shortcutFor(exitCommandId()).has_value());
    EXPECT_EQ(*registry.shortcutFor(exitCommandId()), quitShortcut);

    EXPECT_EQ(registry.findShortcut(controlKey(Key::N)),
              newProjectCommandId());
    EXPECT_EQ(registry.findShortcut(controlKey(Key::O)),
              openProjectCommandId());
    EXPECT_EQ(registry.findShortcut(controlKey(Key::S)),
              saveProjectCommandId());
    EXPECT_EQ(registry.findShortcut(controlShiftKey(Key::S)),
              saveProjectAsCommandId());
    EXPECT_EQ(registry.findShortcut(controlKey(Key::Z)), undoCommandId());
    EXPECT_EQ(registry.findShortcut(controlKey(Key::Y)), redoCommandId());
    EXPECT_EQ(registry.findShortcut(Shortcut{Key::Space, KeyModifier::None}),
              playPauseCommandId());
    EXPECT_EQ(registry.findShortcut(
                  standardShortcut(StandardShortcut::Preferences)),
              openSettingsCommandId());
    EXPECT_EQ(
        registry.findShortcut(standardShortcut(StandardShortcut::Quit)),
        exitCommandId());
}

TEST(ApplicationCommandsTests,
     RegistersUnfinishedOperationsAsUnavailablePlaceholders)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const std::vector<const CommandId *> placeholders{
        &saveProjectCommandId(),
        &saveProjectAsCommandId(),
        &projectSettingsCommandId(),
        &closeProjectCommandId(),
        &undoCommandId(),
        &redoCommandId(),
        &cutCommandId(),
        &copyCommandId(),
        &pasteCommandId(),
        &duplicateCommandId(),
        &deleteCommandId(),
        &defaultWorkspaceCommandId(),
        &zoomInCommandId(),
        &zoomOutCommandId(),
        &resetZoomCommandId(),
        &playPauseCommandId(),
        &stopPlaybackCommandId(),
        &previousFrameCommandId(),
        &nextFrameCommandId(),
        &selectionToolCommandId(),
        &moveToolCommandId(),
        &trimToolCommandId(),
        &splitToolCommandId(),
        &documentationCommandId(),
        &keyboardShortcutsCommandId(),
        &reportIssueCommandId(),
    };

    for (const CommandId *id : placeholders)
    {
        const auto metadata = registry.metadata(*id);
        ASSERT_TRUE(metadata);
        EXPECT_FALSE(metadata.value().name.empty());
        EXPECT_FALSE(metadata.value().description.empty());

        const auto availability =
            registry.availability(*id, CommandContext::application());
        ASSERT_TRUE(availability);
        EXPECT_FALSE(availability.value().isAvailable);
        EXPECT_FALSE(availability.value().reason.empty());

        const auto result =
            registry.execute(*id, CommandContext::application());
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().code(), ErrorCode::CommandUnavailable);
    }

    EXPECT_EQ(host.openSettingsCalls, 0);
    EXPECT_EQ(host.exitCalls, 0);
    EXPECT_EQ(host.togglePanelCalls, 0);
    EXPECT_EQ(host.resetWorkspaceCalls, 0);
    EXPECT_EQ(host.showAboutCalls, 0);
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

TEST(ApplicationCommandsTests, WorkspaceCommandsReflectAndToggleHostState)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto &resetMetadata = registry.metadata(resetWorkspaceCommandId());
    ASSERT_TRUE(resetMetadata);
    EXPECT_EQ(resetMetadata.value().name, "Reset Workspace");
    EXPECT_FALSE(resetMetadata.value().checkable);

    const auto &mediaMetadata = registry.metadata(mediaLibraryPanelCommandId());
    ASSERT_TRUE(mediaMetadata);
    EXPECT_EQ(mediaMetadata.value().name, "Media Library");
    EXPECT_TRUE(mediaMetadata.value().checkable);
    EXPECT_EQ(mediaMetadata.value().icon, std::string("media-library"));

    const auto &propertiesMetadata =
        registry.metadata(propertiesPanelCommandId());
    ASSERT_TRUE(propertiesMetadata);
    EXPECT_TRUE(propertiesMetadata.value().checkable);
    EXPECT_EQ(propertiesMetadata.value().icon, std::string("properties"));

    const auto &timelineMetadata =
        registry.metadata(timelinePanelCommandId());
    ASSERT_TRUE(timelineMetadata);
    EXPECT_TRUE(timelineMetadata.value().checkable);
    EXPECT_EQ(timelineMetadata.value().icon, std::string("timeline"));

    auto availability = registry.availability(
        mediaLibraryPanelCommandId(), CommandContext::application());
    ASSERT_TRUE(availability);
    EXPECT_TRUE(availability.value().isAvailable);
    EXPECT_TRUE(availability.value().checked);

    const auto toggled = registry.execute(mediaLibraryPanelCommandId(),
                                          CommandContext::application());
    ASSERT_TRUE(toggled);
    EXPECT_EQ(host.togglePanelCalls, 1);
    EXPECT_FALSE(host.panelVisibility.at("media_library"));

    availability = registry.availability(mediaLibraryPanelCommandId(),
                                         CommandContext::application());
    ASSERT_TRUE(availability);
    EXPECT_TRUE(availability.value().isAvailable);
    EXPECT_FALSE(availability.value().checked);

    const auto reset = registry.execute(resetWorkspaceCommandId(),
                                        CommandContext::application());
    ASSERT_TRUE(reset);
    EXPECT_EQ(host.resetWorkspaceCalls, 1);

    const auto about =
        registry.execute(aboutCommandId(), CommandContext::application());
    ASSERT_TRUE(about);
    EXPECT_EQ(host.showAboutCalls, 1);
}

TEST(ApplicationCommandsTests,
     WorkspaceUnavailableDisablesWorkspaceAndAboutStillRuns)
{
    CommandRegistry registry;
    FakeApplicationHost host;
    host.workspaceAvailable = false;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const std::vector<const CommandId *> workspaceCommands{
        &resetWorkspaceCommandId(),
        &mediaLibraryPanelCommandId(),
        &propertiesPanelCommandId(),
        &timelinePanelCommandId(),
    };

    for (const CommandId *id : workspaceCommands)
    {
        const auto availability =
            registry.availability(*id, CommandContext::application());
        ASSERT_TRUE(availability);
        EXPECT_FALSE(availability.value().isAvailable);
        EXPECT_FALSE(availability.value().reason.empty());

        const auto rejected =
            registry.execute(*id, CommandContext::application());
        ASSERT_FALSE(rejected);
        EXPECT_EQ(rejected.error().code(), ErrorCode::CommandUnavailable);
    }

    EXPECT_EQ(host.resetWorkspaceCalls, 0);
    EXPECT_EQ(host.togglePanelCalls, 0);

    const auto about =
        registry.execute(aboutCommandId(), CommandContext::application());
    ASSERT_TRUE(about);
    EXPECT_EQ(host.showAboutCalls, 1);
}

TEST(ApplicationCommandsTests,
     WorkspaceHostFailuresAndExceptionsPropagateAsErrors)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    host.toggleResult = Result<void>::failure(
        makeError(ErrorCode::OperationCancelled, "Panel toggle cancelled"));
    const auto toggle = registry.execute(
        mediaLibraryPanelCommandId(), CommandContext::application());
    ASSERT_FALSE(toggle);
    EXPECT_EQ(toggle.error().code(), ErrorCode::OperationCancelled);
    EXPECT_EQ(toggle.error().message(), "Panel toggle cancelled");

    host.throwFromToggle = true;
    const auto thrownToggle = registry.execute(
        mediaLibraryPanelCommandId(), CommandContext::application());
    ASSERT_FALSE(thrownToggle);
    EXPECT_EQ(thrownToggle.error().code(), ErrorCode::InternalFailure);

    host.throwFromResetWorkspace = true;
    const auto reset = registry.execute(resetWorkspaceCommandId(),
                                        CommandContext::application());
    ASSERT_FALSE(reset);
    EXPECT_EQ(reset.error().code(), ErrorCode::InternalFailure);

    host.aboutResult = Result<void>::failure(
        makeError(ErrorCode::ResourceUnavailable, "About unavailable"));
    const auto about =
        registry.execute(aboutCommandId(), CommandContext::application());
    ASSERT_FALSE(about);
    EXPECT_EQ(about.error().code(), ErrorCode::ResourceUnavailable);

    host.throwFromAbout = true;
    const auto thrownAbout =
        registry.execute(aboutCommandId(), CommandContext::application());
    ASSERT_FALSE(thrownAbout);
    EXPECT_EQ(thrownAbout.error().code(), ErrorCode::InternalFailure);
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

TEST(ApplicationCommandsTests, NewProjectCommandInvokesRealHostOperation)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    // newProject is available, not a placeholder.
    const auto availability =
        registry.availability(newProjectCommandId(),
                              CommandContext::application());
    ASSERT_TRUE(availability);
    EXPECT_TRUE(availability.value().isAvailable);

    const auto result =
        registry.execute(newProjectCommandId(), CommandContext::application());
    ASSERT_TRUE(result);
    EXPECT_EQ(host.newProjectCalls, 1);
}

TEST(ApplicationCommandsTests, NewProjectCommandFailurePropagates)
{
    CommandRegistry registry;
    FakeApplicationHost host;
    host.newProjectResult = Result<void>::failure(
        makeError(ErrorCode::ResourceUnavailable, "Cannot create project"));

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto result =
        registry.execute(newProjectCommandId(), CommandContext::application());
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_EQ(host.newProjectCalls, 1);
}

TEST(ApplicationCommandsTests, OpenProjectCommandInvokesRealHostOperation)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto availability =
        registry.availability(openProjectCommandId(),
                              CommandContext::application());
    ASSERT_TRUE(availability);
    EXPECT_TRUE(availability.value().isAvailable);

    const auto result =
        registry.execute(openProjectCommandId(), CommandContext::application());
    ASSERT_TRUE(result);
    EXPECT_EQ(host.openProjectCalls, 1);
    // Menu invocation passes an empty path (file picker is shown by host).
    EXPECT_TRUE(host.lastOpenedProjectPath.empty());
}

TEST(ApplicationCommandsTests, OpenProjectCommandFailurePropagates)
{
    CommandRegistry registry;
    FakeApplicationHost host;
    host.openProjectResult = Result<void>::failure(
        makeError(ErrorCode::FileNotFound, "Project file not found"));

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto result =
        registry.execute(openProjectCommandId(), CommandContext::application());
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::FileNotFound);
    EXPECT_EQ(host.openProjectCalls, 1);
}

TEST(ApplicationCommandsTests, WelcomeCommandInvokesRealHostOperation)
{
    CommandRegistry registry;
    FakeApplicationHost host;

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto availability =
        registry.availability(welcomeCommandId(),
                              CommandContext::application());
    ASSERT_TRUE(availability);
    EXPECT_TRUE(availability.value().isAvailable);

    const auto result =
        registry.execute(welcomeCommandId(), CommandContext::application());
    ASSERT_TRUE(result);
    EXPECT_EQ(host.showWelcomeCalls, 1);
}

TEST(ApplicationCommandsTests, WelcomeCommandFailurePropagates)
{
    CommandRegistry registry;
    FakeApplicationHost host;
    host.showWelcomeResult = Result<void>::failure(
        makeError(ErrorCode::ResourceUnavailable, "Project already open"));

    ASSERT_TRUE(registerApplicationCommands(registry, host));

    const auto result =
        registry.execute(welcomeCommandId(), CommandContext::application());
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_EQ(host.showWelcomeCalls, 1);
}

} // namespace
