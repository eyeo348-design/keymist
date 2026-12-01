// Keymist application entry point.
//
// Startup is delegated to keymist::Application so that main() stays a thin
// boundary between the process and the Qt application object. This is also the
// last-resort boundary for exceptions that escape application construction or
// the event loop.

#include "application/Application.h"
#include "application/ApplicationExitCode.h"
#include "keymist/core/errors/ErrorHandler.h"

#include <cstdio>
#include <exception>

int main(int argc, char *argv[])
{
    try
    {
        keymist::Application app(argc, argv);
        return app.run();
    }
    catch (const std::exception &exception)
    {
        const auto error = keymist::core::errors::fromException(exception);
        keymist::core::errors::report(error);

        std::fprintf(stderr, "Keymist could not continue: %.*s\n",
                     static_cast<int>(error.message().size()),
                     error.message().data());
        return static_cast<int>(keymist::ApplicationExitCode::UnexpectedFailure);
    }
    catch (...)
    {
        const auto error =
            keymist::core::errors::fromException(std::current_exception());
        keymist::core::errors::report(error);

        std::fprintf(stderr,
                     "Keymist could not continue due to an unknown error.\n");
        return static_cast<int>(keymist::ApplicationExitCode::UnexpectedFailure);
    }
}
