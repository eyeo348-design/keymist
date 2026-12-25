#include "keymist/ui/Theme.h"

#include <QApplication>
#include <QStyle>
#include <QStyleFactory>

namespace
{

QColor withAlpha(QColor color, int alpha) noexcept
{
    color.setAlpha(alpha);
    return color;
}

void setDisabledColors(QPalette &palette, const QColor &color) noexcept
{
    palette.setColor(QPalette::Disabled, QPalette::WindowText, color);
    palette.setColor(QPalette::Disabled, QPalette::Text, color);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, color);
    palette.setColor(QPalette::Disabled, QPalette::HighlightedText, color);
}

} // namespace

namespace keymist::ui
{

ThemeColors darkThemeColors()
{
    return ThemeColors{
        QColor(QStringLiteral("#111827")),
        QColor(QStringLiteral("#172554")),
        QColor(QStringLiteral("#1D4ED8")),
        QColor(QStringLiteral("#2563EB")),
        QColor(QStringLiteral("#60A5FA")),
        QColor(QStringLiteral("#93C5FD")),
        QColor(QStringLiteral("#22D3EE")),
        QColor(QStringLiteral("#E0F2FE")),
    };
}

QPalette darkPalette()
{
    const ThemeColors colors = darkThemeColors();

    QPalette palette;
    palette.setColor(QPalette::Window, colors.background);
    palette.setColor(QPalette::WindowText, colors.lightSurface);
    palette.setColor(QPalette::Base, colors.background);
    palette.setColor(QPalette::AlternateBase, colors.secondaryBackground);
    palette.setColor(QPalette::ToolTipBase, colors.secondaryBackground);
    palette.setColor(QPalette::ToolTipText, colors.lightSurface);
    palette.setColor(QPalette::Text, colors.lightSurface);
    palette.setColor(QPalette::Button, colors.secondaryBackground);
    palette.setColor(QPalette::ButtonText, colors.lightSurface);
    palette.setColor(QPalette::BrightText, QColor(Qt::white));
    palette.setColor(QPalette::Link, colors.lightBlue);
    palette.setColor(QPalette::LinkVisited, colors.paleBlue);
    palette.setColor(QPalette::Highlight, colors.accentBlue);
    palette.setColor(QPalette::HighlightedText, QColor(Qt::white));
    palette.setColor(QPalette::PlaceholderText, colors.paleBlue);

    const QColor disabledText = withAlpha(colors.paleBlue, 120);
    setDisabledColors(palette, disabledText);
    palette.setColor(QPalette::Disabled, QPalette::Highlight, colors.primaryBlue);
    palette.setColor(QPalette::Disabled, QPalette::Base, colors.background);

    const QColor disabledLightText = withAlpha(colors.lightSurface, 100);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, disabledLightText);
    palette.setColor(QPalette::Disabled, QPalette::Text, disabledLightText);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabledLightText);

    return palette;
}

QString applicationStyleSheet()
{
    return QStringLiteral(R"(
QMainWindow,
QDialog {
    background-color: #111827;
}

QWidget {
    color: #E0F2FE;
    selection-background-color: #2563EB;
    selection-color: #FFFFFF;
}

QMenuBar {
    background-color: #111827;
    color: #E0F2FE;
    border-bottom: 1px solid rgba(96, 165, 250, 0.24);
    padding: 2px 4px;
}

QMenuBar::item {
    background: transparent;
    border-radius: 4px;
    padding: 5px 10px;
}

QMenuBar::item:selected {
    background-color: #1D4ED8;
    color: #FFFFFF;
}

QMenuBar::item:pressed {
    background-color: #2563EB;
    color: #FFFFFF;
}

QMenu {
    background-color: #172554;
    border: 1px solid rgba(96, 165, 250, 0.38);
    padding: 4px;
}

QMenu::item {
    border-radius: 4px;
    padding: 6px 26px 6px 12px;
}

QMenu::item:selected {
    background-color: #1D4ED8;
    color: #FFFFFF;
}

QMenu::item:disabled {
    color: rgba(147, 197, 253, 0.45);
}

QMenu::separator {
    background-color: rgba(96, 165, 250, 0.22);
    height: 1px;
    margin: 4px 8px;
}

QToolBar {
    background-color: #172554;
    border: none;
    border-bottom: 1px solid rgba(96, 165, 250, 0.24);
    spacing: 4px;
    padding: 4px 8px;
}

QToolBar#keymistHeaderBar {
    background-color: #111827;
    border-bottom: 1px solid rgba(96, 165, 250, 0.2);
    padding: 0px;
    spacing: 0px;
}

QToolBar#mainToolBar {
    background-color: #172554;
    padding: 6px 10px;
}

QToolBar::separator {
    background-color: rgba(96, 165, 250, 0.28);
    width: 1px;
    margin: 6px 6px;
}

QToolButton {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 5px;
    color: #E0F2FE;
    padding: 5px;
}

QToolButton:hover {
    background-color: #1D4ED8;
    border-color: rgba(96, 165, 250, 0.45);
}

QToolButton:pressed {
    background-color: #2563EB;
    border-color: #60A5FA;
}

QToolButton:checked {
    background-color: #2563EB;
    border-color: #60A5FA;
}

QToolButton:focus {
    border-color: #22D3EE;
}

QToolButton:disabled {
    color: rgba(147, 197, 253, 0.4);
}

QDockWidget {
    color: #E0F2FE;
    font-weight: 600;
}

QDockWidget::title {
    background-color: #172554;
    border-bottom: 1px solid rgba(96, 165, 250, 0.28);
    padding: 7px 10px;
    text-align: left;
}

QDockWidget > QWidget {
    background-color: #111827;
}

QStatusBar {
    background-color: #172554;
    border-top: 1px solid rgba(96, 165, 250, 0.28);
    color: #93C5FD;
}

QStatusBar::item {
    border: none;
}

QStatusBar QLabel {
    color: #93C5FD;
    padding: 0px 2px;
}

QLabel#brandLabel {
    color: #E0F2FE;
    font-size: 15px;
    font-weight: 700;
    letter-spacing: 1px;
}

QLabel#projectTitleLabel {
    color: #93C5FD;
    font-size: 13px;
    font-weight: 500;
}

QLabel#unsavedIndicator {
    background-color: rgba(34, 211, 238, 0.14);
    border: 1px solid rgba(34, 211, 238, 0.48);
    border-radius: 8px;
    color: #22D3EE;
    font-size: 11px;
    font-weight: 600;
    padding: 2px 8px;
}

QLabel#panelTitle {
    color: #E0F2FE;
    font-size: 16px;
    font-weight: 600;
}

QLabel#panelDescription {
    color: #93C5FD;
    font-size: 12px;
}

QLabel#statusApplication {
    color: #E0F2FE;
    font-weight: 600;
}

QLabel#statusProject {
    color: #93C5FD;
}

QLabel#statusBackground {
    color: #93C5FD;
}

QLabel#statusNotification {
    color: #60A5FA;
}

QFrame#verticalSeparator {
    background-color: rgba(96, 165, 250, 0.28);
    max-width: 1px;
    min-width: 1px;
}

QToolTip {
    background-color: #172554;
    border: 1px solid #60A5FA;
    color: #E0F2FE;
    padding: 4px 6px;
}
)");
}

void applyDarkTheme(QApplication &application)
{
    if (QStyle *style = QStyleFactory::create(QStringLiteral("Fusion")))
    {
        application.setStyle(style);
    }

    application.setPalette(darkPalette());
    application.setStyleSheet(applicationStyleSheet());
}

} // namespace keymist::ui
