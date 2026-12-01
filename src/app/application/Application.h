#pragma once

#include <QApplication>

class QEvent;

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

    // Last-resort boundary for exceptions thrown by event handlers. Qt does not
    // support exceptions crossing its event loop, so they are converted into an
    // Error, reported, and contained here. This is not an attempt to recover
    // from corrupted state.
    bool notify(QObject *receiver, QEvent *event) override;

private:
    void configure();
    void initializeLogging();
    void shutdownLogging() noexcept;
};

} // namespace keymist
