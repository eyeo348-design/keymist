#include "application/ApplicationCommands.h"

#include "keymist/commands/CommandCategory.h"
#include "keymist/commands/CommandContext.h"
#include "keymist/commands/CommandMetadata.h"
#include "keymist/commands/CommandShortcut.h"
#include "keymist/core/errors/Error.h"

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace keymist::app::commands
{

namespace
{

namespace command_system = ::keymist::commands;

constexpr std::string_view kPlaceholderReason =
    "This feature is not available in this version of Keymist.";
constexpr std::string_view kWorkspaceUnavailableReason =
    "The workspace is not available yet.";

command_system::CommandId parseBuiltInId(std::string_view text)
{
    auto parsed = command_system::CommandId::parse(text);

    if (!parsed)
    {
        // A malformed built-in literal is a programming error caught by tests.
        throw std::logic_error("Invalid built-in command identifier");
    }

    return std::move(parsed).value();
}

command_system::CommandMetadata
makeMetadata(const command_system::CommandId &id, std::string_view name,
             std::string_view description,
             std::optional<command_system::Shortcut> shortcut = std::nullopt,
             std::optional<std::string> icon = std::nullopt,
             bool checkable = false)
{
    return command_system::CommandMetadata{
        id,
        std::string(name),
        std::string(description),
        command_system::CommandCategory::Application,
        std::move(icon),
        shortcut,
        command_system::ShortcutScope::Application,
        command_system::CommandContext::application(),
        checkable,
    };
}

command_system::Shortcut controlKey(command_system::Key key)
{
    return command_system::Shortcut{
        key, command_system::KeyModifier::Control};
}

command_system::Shortcut controlShiftKey(command_system::Key key)
{
    return command_system::Shortcut{
        key, command_system::KeyModifier::Control |
                 command_system::KeyModifier::Shift};
}

command_system::CommandHandler placeholderHandler()
{
    return []() {
        return core::errors::Result<void>::failure(
            core::errors::makeError(
                core::errors::ErrorCode::ResourceUnavailable,
                std::string(kPlaceholderReason))
                .withModule("application"));
    };
}

command_system::CommandAvailabilityProvider
unavailableProvider(std::string reason)
{
    return [reason = std::move(reason)](const command_system::CommandContext &) {
        return command_system::CommandAvailability::unavailable(reason);
    };
}

core::errors::Result<void>
registerPlaceholder(command_system::CommandRegistry &registry,
                    const command_system::CommandId &id,
                    std::string_view name, std::string_view description,
                    std::optional<command_system::Shortcut> shortcut =
                        std::nullopt,
                    std::optional<std::string> icon = std::nullopt,
                    std::string reason = std::string(kPlaceholderReason))
{
    command_system::CommandDefinition definition{
        makeMetadata(id, name, description, shortcut, std::move(icon)),
        unavailableProvider(std::move(reason)),
        placeholderHandler(),
    };

    return registry.registerCommand(std::move(definition));
}

} // namespace

bool ApplicationCommandHost::isWorkspaceAvailable() const noexcept
{
    return false;
}

bool ApplicationCommandHost::isWorkspacePanelVisible(
    std::string_view) const noexcept
{
    return false;
}

core::errors::Result<void>
ApplicationCommandHost::toggleWorkspacePanel(std::string_view)
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            std::string(kWorkspaceUnavailableReason))
            .withModule("application"));
}

core::errors::Result<void> ApplicationCommandHost::resetWorkspace()
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            std::string(kWorkspaceUnavailableReason))
            .withModule("application"));
}

core::errors::Result<void> ApplicationCommandHost::showAbout()
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            std::string(kPlaceholderReason))
            .withModule("application"));
}

core::errors::Result<void> ApplicationCommandHost::newProject()
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            std::string(kPlaceholderReason))
            .withModule("application"));
}

core::errors::Result<void> ApplicationCommandHost::openProject(
    const std::filesystem::path &)
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            std::string(kPlaceholderReason))
            .withModule("application"));
}

core::errors::Result<void> ApplicationCommandHost::showWelcome()
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            std::string(kPlaceholderReason))
            .withModule("application"));
}

core::errors::Result<void> ApplicationCommandHost::importMedia()
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            std::string(kPlaceholderReason))
            .withModule("application"));
}

const command_system::CommandId &openSettingsCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("application.settings.open");
    return id;
}

const command_system::CommandId &exitCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("application.exit");
    return id;
}

const command_system::CommandId &aboutCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("help.about");
    return id;
}

const command_system::CommandId &newProjectCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("project.new");
    return id;
}

const command_system::CommandId &openProjectCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("project.open");
    return id;
}

const command_system::CommandId &saveProjectCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("project.save");
    return id;
}

const command_system::CommandId &saveProjectAsCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("project.save_as");
    return id;
}

const command_system::CommandId &projectSettingsCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("project.settings");
    return id;
}

const command_system::CommandId &closeProjectCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("project.close");
    return id;
}

const command_system::CommandId &importMediaCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("media.import");
    return id;
}

const command_system::CommandId &welcomeCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("application.welcome");
    return id;
}

const command_system::CommandId &undoCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("edit.undo");
    return id;
}

const command_system::CommandId &redoCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("edit.redo");
    return id;
}

const command_system::CommandId &cutCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("edit.cut");
    return id;
}

const command_system::CommandId &copyCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("edit.copy");
    return id;
}

const command_system::CommandId &pasteCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("edit.paste");
    return id;
}

const command_system::CommandId &duplicateCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("edit.duplicate");
    return id;
}

const command_system::CommandId &deleteCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("edit.delete");
    return id;
}

const command_system::CommandId &defaultWorkspaceCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("view.workspace.default");
    return id;
}

const command_system::CommandId &resetWorkspaceCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("view.workspace.reset");
    return id;
}

const command_system::CommandId &zoomInCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("view.zoom.in");
    return id;
}

const command_system::CommandId &zoomOutCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("view.zoom.out");
    return id;
}

const command_system::CommandId &resetZoomCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("view.zoom.reset");
    return id;
}

const command_system::CommandId &mediaLibraryPanelCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("view.panel.media_library");
    return id;
}

const command_system::CommandId &propertiesPanelCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("view.panel.properties");
    return id;
}

const command_system::CommandId &timelinePanelCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("view.panel.timeline");
    return id;
}

const command_system::CommandId &playPauseCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("playback.play_pause");
    return id;
}

const command_system::CommandId &stopPlaybackCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("playback.stop");
    return id;
}

const command_system::CommandId &previousFrameCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("playback.previous_frame");
    return id;
}

const command_system::CommandId &nextFrameCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("playback.next_frame");
    return id;
}

const command_system::CommandId &selectionToolCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("tools.selection");
    return id;
}

const command_system::CommandId &moveToolCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("tools.move");
    return id;
}

const command_system::CommandId &trimToolCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("tools.trim");
    return id;
}

const command_system::CommandId &splitToolCommandId()
{
    static const command_system::CommandId id = parseBuiltInId("tools.split");
    return id;
}

const command_system::CommandId &documentationCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("help.documentation");
    return id;
}

const command_system::CommandId &keyboardShortcutsCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("help.keyboard_shortcuts");
    return id;
}

const command_system::CommandId &reportIssueCommandId()
{
    static const command_system::CommandId id =
        parseBuiltInId("help.report_issue");
    return id;
}

core::errors::Result<void>
registerApplicationCommands(command_system::CommandRegistry &registry,
                            ApplicationCommandHost &host)
{
    command_system::CommandDefinition settings{
        makeMetadata(openSettingsCommandId(), "Preferences...",
                     "Open application preferences.",
                     command_system::standardShortcut(
                         command_system::StandardShortcut::Preferences)),
        [&host](const command_system::CommandContext &) {
            if (host.isSettingsAvailable())
            {
                return command_system::CommandAvailability::available();
            }

            return command_system::CommandAvailability::unavailable(
                "Application settings are unavailable because no configuration "
                "directory could be resolved.");
        },
        [&host]() { return host.openSettings(); },
    };

    const auto settingsRegistered = registry.registerCommand(std::move(settings));

    if (!settingsRegistered)
    {
        return settingsRegistered;
    }

    command_system::CommandDefinition exit{
        makeMetadata(exitCommandId(), "Exit",
                     "Close the main window and exit Keymist.",
                     command_system::standardShortcut(
                         command_system::StandardShortcut::Quit)),
        [](const command_system::CommandContext &) {
            return command_system::CommandAvailability::available();
        },
        [&host]() { return host.exitApplication(); },
    };

    const auto exitRegistered = registry.registerCommand(std::move(exit));

    if (!exitRegistered)
    {
        return exitRegistered;
    }

    command_system::CommandDefinition about{
        makeMetadata(aboutCommandId(), "About Keymist",
                     "Show information about Keymist."),
        [](const command_system::CommandContext &) {
            return command_system::CommandAvailability::available();
        },
        [&host]() { return host.showAbout(); },
    };

    const auto aboutRegistered = registry.registerCommand(std::move(about));

    if (!aboutRegistered)
    {
        return aboutRegistered;
    }

    command_system::CommandDefinition importMedia{
        makeMetadata(importMediaCommandId(), "Import Media…",
                     "Import media files into the current project.",
                     std::nullopt, std::nullopt, false),
        [&host](const command_system::CommandContext &) {
            return command_system::CommandAvailability::available();
        },
        [&host]() { return host.importMedia(); },
    };

    const auto importMediaRegistered =
        registry.registerCommand(std::move(importMedia));

    if (!importMediaRegistered)
    {
        return importMediaRegistered;
    }

    command_system::CommandDefinition newProject{
        makeMetadata(newProjectCommandId(), "New Project",
                     "Create a new Keymist project.",
                     command_system::Shortcut{
                         command_system::Key::N,
                         command_system::KeyModifier::Control},
                     "new-project"),
        [&host](const command_system::CommandContext &) {
            return command_system::CommandAvailability::available();
        },
        [&host]() { return host.newProject(); },
    };

    const auto newProjectRegistered =
        registry.registerCommand(std::move(newProject));

    if (!newProjectRegistered)
    {
        return newProjectRegistered;
    }

    command_system::CommandDefinition openProject{
        makeMetadata(openProjectCommandId(), "Open Project…",
                     "Open an existing Keymist project.",
                     command_system::Shortcut{
                         command_system::Key::O,
                         command_system::KeyModifier::Control},
                     "open-project"),
        [&host](const command_system::CommandContext &) {
            return command_system::CommandAvailability::available();
        },
        [&host]() {
            // When invoked from the menu without a specific path, the host
            // (Application) opens a file picker to select a project file.
            return host.openProject({});
        },
    };

    const auto openProjectRegistered =
        registry.registerCommand(std::move(openProject));

    if (!openProjectRegistered)
    {
        return openProjectRegistered;
    }

    command_system::CommandDefinition welcome{
        makeMetadata(welcomeCommandId(), "Welcome Screen",
                     "Show the Keymist welcome screen."),
        [&host](const command_system::CommandContext &) {
            return command_system::CommandAvailability::available();
        },
        [&host]() { return host.showWelcome(); },
    };

    const auto welcomeRegistered =
        registry.registerCommand(std::move(welcome));

    if (!welcomeRegistered)
    {
        return welcomeRegistered;
    }

    command_system::CommandDefinition resetWorkspace{
        makeMetadata(resetWorkspaceCommandId(), "Reset Workspace",
                     "Restore the default panel arrangement and reopen closed "
                     "panels."),
        [&host](const command_system::CommandContext &) {
            if (host.isWorkspaceAvailable())
            {
                return command_system::CommandAvailability::available();
            }

            return command_system::CommandAvailability::unavailable(
                std::string(kWorkspaceUnavailableReason));
        },
        [&host]() { return host.resetWorkspace(); },
    };

    const auto resetWorkspaceRegistered =
        registry.registerCommand(std::move(resetWorkspace));

    if (!resetWorkspaceRegistered)
    {
        return resetWorkspaceRegistered;
    }

    const auto registerPanel =
        [&registry, &host](const command_system::CommandId &id,
                           std::string_view name, std::string_view description,
                           std::string icon,
                           std::string_view panelId) -> core::errors::Result<void> {
        command_system::CommandDefinition definition{
            makeMetadata(id, name, description, std::nullopt,
                         std::move(icon), true),
            [&host, panelId](const command_system::CommandContext &) {
                if (!host.isWorkspaceAvailable())
                {
                    return command_system::CommandAvailability::unavailable(
                        std::string(kWorkspaceUnavailableReason));
                }

                return command_system::CommandAvailability{
                    true, host.isWorkspacePanelVisible(panelId), {}};
            },
            [&host, panelId]() {
                return host.toggleWorkspacePanel(panelId);
            },
        };

        return registry.registerCommand(std::move(definition));
    };

    const auto mediaPanel = registerPanel(
        mediaLibraryPanelCommandId(), "Media Library",
        "Show or hide the Media Library panel.", "media-library",
        "media_library");
    if (!mediaPanel)
    {
        return mediaPanel;
    }

    const auto propertiesPanel = registerPanel(
        propertiesPanelCommandId(), "Properties",
        "Show or hide the Properties panel.", "properties", "properties");
    if (!propertiesPanel)
    {
        return propertiesPanel;
    }

    const auto timelinePanel = registerPanel(
        timelinePanelCommandId(), "Timeline",
        "Show or hide the Timeline panel.", "timeline", "timeline");
    if (!timelinePanel)
    {
        return timelinePanel;
    }

    const command_system::Shortcut spaceShortcut{
        command_system::Key::Space, command_system::KeyModifier::None};

    struct PlaceholderRegistration
    {
        const command_system::CommandId *id;
        std::string_view name;
        std::string_view description;
        std::optional<command_system::Shortcut> shortcut;
        std::optional<std::string> icon;
        std::string reason;
    };

    const PlaceholderRegistration placeholders[] = {
        {&saveProjectCommandId(), "Save", "Save the current project.",
         controlKey(command_system::Key::S), "save",
         std::string(kPlaceholderReason)},
        {&saveProjectAsCommandId(), "Save As",
         "Save the current project to a new file.",
         controlShiftKey(command_system::Key::S), "save",
         std::string(kPlaceholderReason)},
        {&projectSettingsCommandId(), "Project Settings",
         "Edit settings for the current project.", std::nullopt,
         std::nullopt, std::string(kPlaceholderReason)},
        {&closeProjectCommandId(), "Close Project",
         "Close the current project.", std::nullopt, std::nullopt,
         std::string(kPlaceholderReason)},
        {&undoCommandId(), "Undo", "Undo the last editing operation.",
         controlKey(command_system::Key::Z), "undo",
         std::string(kPlaceholderReason)},
        {&redoCommandId(), "Redo",
         "Redo the last undone editing operation.",
         controlKey(command_system::Key::Y), "redo",
         std::string(kPlaceholderReason)},
        {&cutCommandId(), "Cut", "Cut the selected items to the clipboard.",
         std::nullopt, std::nullopt, std::string(kPlaceholderReason)},
        {&copyCommandId(), "Copy",
         "Copy the selected items to the clipboard.", std::nullopt,
         std::nullopt, std::string(kPlaceholderReason)},
        {&pasteCommandId(), "Paste", "Paste items from the clipboard.",
         std::nullopt, std::nullopt, std::string(kPlaceholderReason)},
        {&duplicateCommandId(), "Duplicate",
         "Create a copy of the selected items.", std::nullopt,
         std::nullopt, std::string(kPlaceholderReason)},
        {&deleteCommandId(), "Delete", "Delete the selected items.",
         std::nullopt, std::nullopt, std::string(kPlaceholderReason)},
        {&defaultWorkspaceCommandId(), "Default Workspace",
         "Switch to the default workspace layout.", std::nullopt,
         std::nullopt, std::string(kWorkspaceUnavailableReason)},
        {&zoomInCommandId(), "Zoom In", "Zoom in on the preview.",
         std::nullopt, std::nullopt, std::string(kPlaceholderReason)},
        {&zoomOutCommandId(), "Zoom Out", "Zoom out of the preview.",
         std::nullopt, std::nullopt, std::string(kPlaceholderReason)},
        {&resetZoomCommandId(), "Reset Zoom",
         "Return the preview to its default zoom level.", std::nullopt,
         std::nullopt, std::string(kPlaceholderReason)},
        {&playPauseCommandId(), "Play/Pause",
         "Start or pause playback.", spaceShortcut, std::nullopt,
         std::string(kPlaceholderReason)},
        {&stopPlaybackCommandId(), "Stop",
         "Stop playback and return to the start.", std::nullopt,
         std::nullopt, std::string(kPlaceholderReason)},
        {&previousFrameCommandId(), "Previous Frame",
         "Move to the previous frame.", std::nullopt, std::nullopt,
         std::string(kPlaceholderReason)},
        {&nextFrameCommandId(), "Next Frame", "Move to the next frame.",
         std::nullopt, std::nullopt, std::string(kPlaceholderReason)},
        {&selectionToolCommandId(), "Selection Tool",
         "Select clips and timeline items.", std::nullopt, "selection",
         std::string(kPlaceholderReason)},
        {&moveToolCommandId(), "Move Tool",
         "Move selected clips along the timeline.", std::nullopt, "move",
         std::string(kPlaceholderReason)},
        {&trimToolCommandId(), "Trim Tool",
         "Trim the edges of a selected clip.", std::nullopt,
         std::nullopt, std::string(kPlaceholderReason)},
        {&splitToolCommandId(), "Split Tool",
         "Split a clip at the playhead.", std::nullopt, "split",
         std::string(kPlaceholderReason)},
        {&documentationCommandId(), "Documentation",
         "Open the Keymist documentation.", std::nullopt, std::nullopt,
         std::string(kPlaceholderReason)},
        {&keyboardShortcutsCommandId(), "Keyboard Shortcuts",
         "Show the keyboard shortcut reference.", std::nullopt,
         std::nullopt, std::string(kPlaceholderReason)},
        {&reportIssueCommandId(), "Report an Issue",
         "Open the issue tracker to report a problem.", std::nullopt,
         std::nullopt, std::string(kPlaceholderReason)},
    };

    for (const PlaceholderRegistration &placeholder : placeholders)
    {
        const auto registered = registerPlaceholder(
            registry, *placeholder.id, placeholder.name,
            placeholder.description, placeholder.shortcut, placeholder.icon,
            placeholder.reason);
        if (!registered)
        {
            return registered;
        }
    }

    return core::errors::Result<void>::success();
}

} // namespace keymist::app::commands
