#pragma once

#include "keymist/core/errors/Result.h"

#include <cstdint>
#include <span>

namespace keymist::core::uuid::detail
{

// Fills the whole buffer from the platform CSPRNG.
//
// Never falls back to a non-cryptographic source. If the platform source is
// unavailable or fails, the operation returns ErrorCode::ResourceUnavailable
// and the buffer contents must not be used.
[[nodiscard]] core::errors::Result<void>
fillSecureRandom(std::span<std::uint8_t> buffer);

} // namespace keymist::core::uuid::detail
