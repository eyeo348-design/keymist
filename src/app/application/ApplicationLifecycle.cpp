#include "application/ApplicationLifecycle.h"

#include "keymist/core/errors/ErrorHandler.h"

#include <exception>
#include <string>
#include <utility>

namespace keymist
{

namespace
{

core::errors::Result<void>
invalidTransition(ApplicationState from, ApplicationState to)
{
    std::string detail;
    detail.reserve(32);
    detail.append(toString(from));
    detail.append(" -> ");
    detail.append(toString(to));

    return core::errors::Result<void>::failure(
        core::errors::makeError(core::errors::ErrorCode::InternalFailure,
                                "Invalid application state transition")
            .withModule("application")
            .withDetail(std::move(detail)));
}

} // namespace

ApplicationLifecycle::~ApplicationLifecycle()
{
    // Safety net for early returns and exceptions. The application normally
    // calls completeShutdown() explicitly so cleanup failures can influence the
    // exit code.
    (void)completeShutdown();
}

core::errors::Result<void> ApplicationLifecycle::beginInitialization()
{
    if (!canTransition(state_, ApplicationState::Initializing))
    {
        return invalidTransition(state_, ApplicationState::Initializing);
    }

    state_ = ApplicationState::Initializing;
    return core::errors::Result<void>::success();
}

core::errors::Result<void>
ApplicationLifecycle::initialize(std::string name, StartupAction startup,
                                 CleanupAction cleanup)
{
    if (state_ != ApplicationState::Initializing)
    {
        return invalidTransition(state_, ApplicationState::Initializing);
    }

    if (!startup)
    {
        return core::errors::Result<void>::failure(
            core::errors::makeError(core::errors::ErrorCode::InternalFailure,
                                    "Startup step has no action")
                .withModule("application")
                .withContext("during startup step '" + name + "'"));
    }

    core::errors::Result<void> result =
        core::errors::Result<void>::success();

    try
    {
        result = startup();
    }
    catch (...)
    {
        result = core::errors::Result<void>::failure(
            core::errors::fromException(std::current_exception()));
    }

    if (!result)
    {
        const auto error =
            result.error().withContext("during startup step '" + name + "'");

        recordFailure(error);
        return core::errors::Result<void>::failure(error);
    }

    // Only successful steps are recorded, so cleanup never touches a component
    // that did not finish initializing.
    steps_.push_back(Step{std::move(name), std::move(cleanup)});
    return core::errors::Result<void>::success();
}

core::errors::Result<void> ApplicationLifecycle::markReady()
{
    if (!canTransition(state_, ApplicationState::Ready))
    {
        return invalidTransition(state_, ApplicationState::Ready);
    }

    state_ = ApplicationState::Ready;
    return core::errors::Result<void>::success();
}

core::errors::Result<void> ApplicationLifecycle::markRunning()
{
    if (!canTransition(state_, ApplicationState::Running))
    {
        return invalidTransition(state_, ApplicationState::Running);
    }

    state_ = ApplicationState::Running;
    return core::errors::Result<void>::success();
}

bool ApplicationLifecycle::requestShutdown() noexcept
{
    if (!canTransition(state_, ApplicationState::ShuttingDown))
    {
        return false;
    }

    state_ = ApplicationState::ShuttingDown;
    return true;
}

bool ApplicationLifecycle::completeShutdown() noexcept
{
    if (cleanupComplete_)
    {
        state_ = ApplicationState::Stopped;
        return true;
    }

    if (state_ == ApplicationState::Ready ||
        state_ == ApplicationState::Running)
    {
        (void)requestShutdown();
    }

    const bool cleanupOk = runCleanup();
    cleanupComplete_ = true;
    state_ = ApplicationState::Stopped;

    return cleanupOk;
}

void ApplicationLifecycle::recordFailure(
    const core::errors::Error &error) noexcept
{
    try
    {
        if (!failure_)
        {
            failure_ = error;
        }

        if (canTransition(state_, ApplicationState::Failed))
        {
            state_ = ApplicationState::Failed;
        }
    }
    catch (...)
    {
        // Failure recording is a diagnostic aid. It must never throw from a
        // noexcept path or hide the original error.
    }
}

bool ApplicationLifecycle::runCleanup() noexcept
{
    bool cleanupOk = true;

    for (auto step = steps_.rbegin(); step != steps_.rend(); ++step)
    {
        if (!step->cleanup)
        {
            continue;
        }

        try
        {
            step->cleanup();
        }
        catch (...)
        {
            cleanupOk = false;

            try
            {
                core::errors::report(
                    core::errors::fromException(std::current_exception()),
                    "during shutdown cleanup of '" + step->name + "'");
            }
            catch (...)
            {
                // Reporting must not prevent the remaining cleanup actions.
            }
        }
    }

    try
    {
        steps_.clear();
    }
    catch (...)
    {
        // Destruction of cleanup callbacks is expected to be noexcept. Keep
        // shutdown best-effort if an implementation violates that.
    }

    return cleanupOk;
}

} // namespace keymist
