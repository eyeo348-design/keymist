#pragma once

#include <QMainWindow>

class QAction;

namespace keymist::ui
{

// Minimal top-level window used to verify the Qt 6 Widgets integration. It
// deliberately contains no editor interface; those panels are added in later
// development phases.
class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    // Enables or disables the Settings action. The application disables it when
    // no configuration directory is available.
    void setSettingsAvailable(bool available);

signals:
    // Emitted when the user chooses File > Settings. The application owns the
    // dialog and the configuration service.
    void settingsRequested();

private:
    QAction *settingsAction_ = nullptr;
};

} // namespace keymist::ui
