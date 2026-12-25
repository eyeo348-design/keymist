#pragma once

#include <QIcon>

#include <string_view>

namespace keymist::ui
{

// Original, programmatically drawn interface icons. They are authored for
// Keymist, use only the centralized theme palette, and require no third-party
// or copyrighted assets.
enum class IconName
{
    Application,
    NewProject,
    OpenProject,
    Save,
    Undo,
    Redo,
    Selection,
    Move,
    Split,
    MediaLibrary,
    PreviewMonitor,
    Properties,
    Timeline,
};

[[nodiscard]] QIcon icon(IconName name);

// Resolves the stable icon names stored in command metadata. Returns a null
// QIcon for unknown names so callers can fall back to a resource path.
[[nodiscard]] QIcon iconFromName(std::string_view name);

} // namespace keymist::ui
