#pragma once

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCode.h"

#include <string>
#include <utility>

namespace keymist::project_io::detail
{

// All project-file errors use the shared error system. The module name is
// "project_io"; the root cause code is preserved so callers can distinguish
// malformed files, unsupported versions, resource limits, and I/O failures.
inline core::errors::Error ioError(core::errors::ErrorCode code,
                                   std::string message,
                                   std::string detail = {})
{
    return core::errors::makeError(code, std::move(message))
        .withModule("project_io")
        .withDetail(std::move(detail));
}

} // namespace keymist::project_io::detail
