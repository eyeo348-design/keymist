#pragma once

#include <QColor>
#include <QPalette>
#include <QString>

class QApplication;

namespace keymist::ui
{

// Centralized dark palette for the Keymist interface. Every widget style is
// derived from these values in Theme.cpp; widgets do not duplicate color
// literals.
struct ThemeColors final
{
    QColor background;
    QColor secondaryBackground;
    QColor primaryBlue;
    QColor accentBlue;
    QColor lightBlue;
    QColor paleBlue;
    QColor cyan;
    QColor lightSurface;
};

// The documented Keymist dark palette.
[[nodiscard]] ThemeColors darkThemeColors();

// Builds the application palette from darkThemeColors(). The palette covers
// normal, inactive, and disabled color groups so native dialogs and menus stay
// readable with the centralized theme.
[[nodiscard]] QPalette darkPalette();

// Application-wide style sheet. Selectors rely on stable object names or
// dynamic properties set by the presentation widgets, keeping per-widget
// styles out of the widget implementations.
[[nodiscard]] QString applicationStyleSheet();

// Applies the Fusion style, the centralized palette, and the application-wide
// style sheet to the owning QApplication. It is called once by the application
// composition root before any window is created and is safe to call again.
void applyDarkTheme(QApplication &application);

} // namespace keymist::ui
