#pragma once

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCode.h"

#include <string>
#include <utility>

namespace keymist::media::detail
{

// Every media-module error uses the shared error system. The code names the
// failure while module metadata identifies the media layer. Creating an error
// never logs.
inline core::errors::Error mediaError(core::errors::ErrorCode code,
                                      std::string message,
                                      std::string detail = {})
{
    return core::errors::makeError(code, std::move(message))
        .withModule("media")
        .withDetail(std::move(detail));
}

} // namespace keymist::media::detail
