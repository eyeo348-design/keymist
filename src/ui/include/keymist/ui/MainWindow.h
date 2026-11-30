#pragma once

#include <QMainWindow>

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
};

} // namespace keymist::ui
