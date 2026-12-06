#pragma once

#include "keymist/core/errors/Error.h"

#include <string>
#include <utility>

namespace keymist::core::video::detail
{

// Every validation failure in this module is an invalid argument in the core
// category. The message names the kind of value; the detail explains the exact
// rule that failed. Creating an Error never logs.
inline core::errors::Error videoError(std::string message, std::string detail)
{
    return core::errors::makeError(core::errors::ErrorCode::InvalidArgument,
                                   core::errors::ErrorCategory::Core,
                                   std::move(message))
        .withModule("core.video")
        .withDetail(std::move(detail));
}

} // namespace keymist::core::video::detail
