#pragma once

#include <QApplication>

namespace keymist
{

// Owns the Qt application object and the startup sequence. The main window is
// created only when the event loop starts, keeping startup policy separate from
// the window implementation.
class Application final : public QApplication
{
public:
    Application(int &argc, char **argv);
    ~Application() override;

    // Creates the main window, shows it, and runs the Qt event loop. The return
    // value is the process exit code.
    int run();

private:
    void configure();
    void initializeLogging();
    void shutdownLogging() noexcept;
};

} // namespace keymist
