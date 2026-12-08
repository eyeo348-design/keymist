#pragma once

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCode.h"

#include <string>
#include <utility>

namespace keymist::project::detail
{

// Every project-module error uses the shared error system. InvalidProject keeps
// its Project category; InvalidArgument keeps its General category. Creating an
// error never logs.
inline core::errors::Error projectError(core::errors::ErrorCode code,
                                        std::string message,
                                        std::string detail = {})
{
    return core::errors::makeError(code, std::move(message))
        .withModule("project")
        .withDetail(std::move(detail));
}

} // namespace keymist::project::detail
