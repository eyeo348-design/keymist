#pragma once

#include <string_view>

namespace keymist
{

// Process exit codes. These are application-level results, not internal
// ErrorCode values. Keep the set small and stable so scripts and packaging
// tools can rely on it.
enum class ApplicationExitCode : int
{
    // The event loop ended normally and cleanup completed.
    Success = 0,

    // A required startup step failed. The application never became Ready.
    StartupFailure = 1,

    // An unexpected failure reached the process boundary, or the Qt event loop
    // requested a nonzero exit code.
    UnexpectedFailure = 2,

    // The event loop ended normally, but a component reported a cleanup
    // failure during shutdown.
    ShutdownFailure = 3,
};

constexpr std::string_view toString(ApplicationExitCode code) noexcept
{
    switch (code)
    {
    case ApplicationExitCode::Success:
        return "Success";
    case ApplicationExitCode::StartupFailure:
        return "StartupFailure";
    case ApplicationExitCode::UnexpectedFailure:
        return "UnexpectedFailure";
    case ApplicationExitCode::ShutdownFailure:
        return "ShutdownFailure";
    }

    return "UnknownApplicationExitCode";
}

} // namespace keymist
