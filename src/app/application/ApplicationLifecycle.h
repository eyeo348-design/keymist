#pragma once

#include "application/ApplicationState.h"
#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/Result.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace keymist
{

// Coordinates the application lifecycle without depending on Qt.
//
// The class owns three things:
//
// - the current ApplicationState and its transition rules;
// - an ordered list of successfully initialized startup steps;
// - the cleanup actions recorded for those steps.
//
// Startup actions return Result<void>. A failing action stops initialization,
// records the first failure, and moves the lifecycle to Failed. Cleanup actions
// are registered only after their startup action succeeds, so a component that
// never initialized is never cleaned up.
//
// Cleanup runs in reverse initialization order. This is the order required by
// the application: the main window is released before logging is shut down.
//
// The class does not log and does not show windows. The application layer owns
// user-visible behavior and error reporting.
class ApplicationLifecycle final
{
public:
    using StartupAction = std::function<core::errors::Result<void>()>;
    using CleanupAction = std::function<void()>;

    ApplicationLifecycle() = default;
    ~ApplicationLifecycle();

    ApplicationLifecycle(const ApplicationLifecycle &) = delete;
    ApplicationLifecycle &operator=(const ApplicationLifecycle &) = delete;
    ApplicationLifecycle(ApplicationLifecycle &&) = delete;
    ApplicationLifecycle &operator=(ApplicationLifecycle &&) = delete;

    [[nodiscard]] ApplicationState state() const noexcept
    {
        return state_;
    }

    [[nodiscard]] bool isInitializing() const noexcept
    {
        return state_ == ApplicationState::Initializing;
    }

    [[nodiscard]] bool isReady() const noexcept
    {
        return state_ == ApplicationState::Ready;
    }

    [[nodiscard]] bool isRunning() const noexcept
    {
        return state_ == ApplicationState::Running;
    }

    [[nodiscard]] bool isShuttingDown() const noexcept
    {
        return state_ == ApplicationState::ShuttingDown;
    }

    [[nodiscard]] bool isStopped() const noexcept
    {
        return state_ == ApplicationState::Stopped;
    }

    [[nodiscard]] bool hasFailed() const noexcept
    {
        return state_ == ApplicationState::Failed;
    }

    [[nodiscard]] bool hasFailure() const noexcept
    {
        return failure_.has_value();
    }

    // The first failure recorded during startup or normal operation. The
    // pointer is valid until the lifecycle is destroyed. Returns nullptr when
    // no failure has been recorded.
    [[nodiscard]] const core::errors::Error *failure() const noexcept
    {
        return failure_ ? &*failure_ : nullptr;
    }

    // Number of steps that initialized successfully and have not been cleaned
    // up yet. Useful for diagnostics and tests.
    [[nodiscard]] std::size_t initializedStepCount() const noexcept
    {
        return steps_.size();
    }

    // Uninitialized -> Initializing. Fails without changing state when called
    // from any other state.
    [[nodiscard]] core::errors::Result<void> beginInitialization();

    // Runs one startup step while in Initializing. On success, `cleanup` is
    // recorded and will run during completeShutdown(). On failure, the first
    // error is recorded, the lifecycle moves to Failed, and the error is
    // returned. A failing step's cleanup is never recorded.
    //
    // Exceptions thrown by `startup` are converted with fromException and
    // treated as an internal failure.
    [[nodiscard]] core::errors::Result<void>
    initialize(std::string name, StartupAction startup,
               CleanupAction cleanup = {});

    // Initializing -> Ready. The main window may be shown after this succeeds.
    [[nodiscard]] core::errors::Result<void> markReady();

    // Ready -> Running. Call this immediately before entering the event loop.
    [[nodiscard]] core::errors::Result<void> markRunning();

    // Requests shutdown from Ready or Running. Returns true when the state
    // changed to ShuttingDown. Returns false when the lifecycle is already
    // shutting down, stopped, failed, or still initializing.
    bool requestShutdown() noexcept;

    // Runs recorded cleanup actions in reverse order and ends in Stopped.
    //
    // Idempotent: repeated calls do nothing. Returns true when every cleanup
    // action completed; false when at least one threw. A throwing cleanup does
    // not stop the remaining cleanup actions. Cleanup exceptions are converted
    // and reported once each.
    //
    // This is the final teardown operation and may be called from any state.
    // It is the only operation that finalizes an Uninitialized or Initializing
    // lifecycle.
    [[nodiscard]] bool completeShutdown() noexcept;

    // Records a failure without running cleanup. The first failure is kept;
    // later failures do not replace it. The state moves to Failed when the
    // current state allows it (Initializing, Ready, Running).
    void recordFailure(const core::errors::Error &error) noexcept;

private:
    struct Step
    {
        std::string name;
        CleanupAction cleanup;
    };

    bool runCleanup() noexcept;

    ApplicationState state_ = ApplicationState::Uninitialized;
    std::vector<Step> steps_;
    std::optional<core::errors::Error> failure_;
    bool cleanupComplete_ = false;
};

} // namespace keymist
