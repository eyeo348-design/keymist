#pragma once

#include "keymist/commands/CommandId.h"
#include "keymist/commands/CommandRegistry.h"
#include "keymist/core/errors/Result.h"

#include <filesystem>
#include <string_view>

namespace keymist::app::commands
{

// Stable identifiers of the application-level commands available to the main
// window. Commands with no implemented behavior are registered as unavailable
// placeholders and are exposed as disabled actions.
[[nodiscard]] const ::keymist::commands::CommandId &openSettingsCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &exitCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &aboutCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &newProjectCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &openProjectCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &saveProjectCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &saveProjectAsCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &projectSettingsCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &closeProjectCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &importMediaCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &welcomeCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &undoCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &redoCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &cutCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &copyCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &pasteCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &duplicateCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &deleteCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &defaultWorkspaceCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &resetWorkspaceCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &zoomInCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &zoomOutCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &resetZoomCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &mediaLibraryPanelCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &propertiesPanelCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &timelinePanelCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &playPauseCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &stopPlaybackCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &previousFrameCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &nextFrameCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &selectionToolCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &moveToolCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &trimToolCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &splitToolCommandId();

[[nodiscard]] const ::keymist::commands::CommandId &documentationCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &keyboardShortcutsCommandId();
[[nodiscard]] const ::keymist::commands::CommandId &reportIssueCommandId();

// The application operations invoked by the registered commands.
//
// The command definitions live in the Qt-independent application layer so they
// can be tested without a GUI. Application implements this host interface using
// its real ConfigurationService, SettingsDialog, MainWindow, and metadata. Host
// methods report expected failures with Result instead of throwing.
class ApplicationCommandHost
{
public:
    virtual ~ApplicationCommandHost() = default;

    [[nodiscard]] virtual bool isSettingsAvailable() const noexcept = 0;
    [[nodiscard]] virtual core::errors::Result<void> openSettings() = 0;
    [[nodiscard]] virtual core::errors::Result<void> exitApplication() = 0;

    // The remaining operations were added with the main window foundation.
    // Implementations that do not support them inherit safe unavailable
    // behavior instead of pretending an operation succeeded.
    [[nodiscard]] virtual bool isWorkspaceAvailable() const noexcept;
    [[nodiscard]] virtual bool
    isWorkspacePanelVisible(std::string_view panelId) const noexcept;
    [[nodiscard]] virtual core::errors::Result<void>
    toggleWorkspacePanel(std::string_view panelId);
    [[nodiscard]] virtual core::errors::Result<void> resetWorkspace();
    [[nodiscard]] virtual core::errors::Result<void> showAbout();

    // Imports media into the active project. Opens the import dialog when a
    // main window is available; otherwise reports unavailable.
    [[nodiscard]] virtual core::errors::Result<void> importMedia();

    // Creates a new project and makes it the active project. Shows any project
    // name/location dialog the host requires. Reports success when the project
    // has been created and made active.
    [[nodiscard]] virtual core::errors::Result<void> newProject();

    // Opens the project at the given path and makes it the active project.
    // Reports failure when the file is missing, inaccessible, or not a valid
    // Keymist project.
    [[nodiscard]] virtual core::errors::Result<void>
    openProject(const std::filesystem::path &path);

    // Shows the welcome screen when no project is active. Reports
    // ResourceUnavailable when a project is already open and the host does not
    // support returning to the welcome screen while a project is active.
    [[nodiscard]] virtual core::errors::Result<void> showWelcome();
};

// Registers the complete Keymist command set. Real handlers delegate to the
// host only for operations that exist today; unfinished operations are
// registered as unavailable placeholders with documented reasons. The caller
// owns the registry and the host and must keep both alive for as long as the
// commands can be invoked.
[[nodiscard]] core::errors::Result<void>
registerApplicationCommands(::keymist::commands::CommandRegistry &registry,
                            ApplicationCommandHost &host);

} // namespace keymist::app::commands
