#pragma once

#include <string_view>

namespace keymist
{

// Explicit lifecycle states for the whole application. The state machine is
// intentionally small: it describes startup, normal operation, and shutdown,
// not the state of individual editor panels.
enum class ApplicationState : int
{
    // Constructed, but startup has not begun. No component may be used yet.
    Uninitialized = 0,

    // Startup steps are running. The main window is not visible.
    Initializing,

    // Every required startup step succeeded. The window may be shown, but the
    // Qt event loop is not running yet.
    Ready,

    // The Qt event loop is running and the application is interactive.
    Running,

    // Shutdown has been requested. No new work should start; cleanup is due.
    ShuttingDown,

    // Cleanup finished. This is a terminal state.
    Stopped,

    // A required startup step or a later unrecoverable failure was recorded.
    // Cleanup still runs before the application reaches Stopped.
    Failed,
};

// Stable diagnostic name. This is not user-facing text.
constexpr std::string_view toString(ApplicationState state) noexcept
{
    switch (state)
    {
    case ApplicationState::Uninitialized:
        return "Uninitialized";
    case ApplicationState::Initializing:
        return "Initializing";
    case ApplicationState::Ready:
        return "Ready";
    case ApplicationState::Running:
        return "Running";
    case ApplicationState::ShuttingDown:
        return "ShuttingDown";
    case ApplicationState::Stopped:
        return "Stopped";
    case ApplicationState::Failed:
        return "Failed";
    }

    return "UnknownApplicationState";
}

// Normal transition rules:
//
//   Uninitialized -> Initializing
//   Initializing  -> Ready | Failed
//   Ready         -> Running | ShuttingDown | Failed
//   Running       -> ShuttingDown | Failed
//   ShuttingDown  -> Stopped
//   Failed        -> Stopped
//   Stopped       -> (terminal)
//
// `completeShutdown()` is the final teardown and always ends in Stopped; it is
// the only operation allowed to finalize an Uninitialized or Initializing
// lifecycle. Every other transition is checked with this function.
constexpr bool canTransition(ApplicationState from,
                             ApplicationState to) noexcept
{
    switch (from)
    {
    case ApplicationState::Uninitialized:
        return to == ApplicationState::Initializing;
    case ApplicationState::Initializing:
        return to == ApplicationState::Ready || to == ApplicationState::Failed;
    case ApplicationState::Ready:
        return to == ApplicationState::Running ||
               to == ApplicationState::ShuttingDown ||
               to == ApplicationState::Failed;
    case ApplicationState::Running:
        return to == ApplicationState::ShuttingDown ||
               to == ApplicationState::Failed;
    case ApplicationState::ShuttingDown:
        return to == ApplicationState::Stopped;
    case ApplicationState::Failed:
        return to == ApplicationState::Stopped;
    case ApplicationState::Stopped:
        return false;
    }

    return false;
}

} // namespace keymist
