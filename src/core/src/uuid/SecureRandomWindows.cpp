#include "SecureRandom.h"

#include "keymist/core/errors/Error.h"

#include <windows.h>

#include <bcrypt.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>

namespace keymist::core::uuid::detail
{

namespace
{

core::errors::Result<void> randomFailure(NTSTATUS status)
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            "Secure random number generation failed")
            .withModule("core.uuid")
            .withDetail("BCryptGenRandom returned status " +
                        std::to_string(static_cast<long>(status))));
}

} // namespace

core::errors::Result<void> fillSecureRandom(std::span<std::uint8_t> buffer)
{
    std::size_t offset = 0;

    while (offset < buffer.size())
    {
        const auto remaining = buffer.size() - offset;
        const auto chunk = static_cast<ULONG>(
            std::min<std::size_t>(remaining,
                                  (std::numeric_limits<ULONG>::max)()));

        const NTSTATUS status =
            BCryptGenRandom(nullptr, buffer.data() + offset, chunk,
                            BCRYPT_USE_SYSTEM_PREFERRED_RNG);

        if (status < 0)
        {
            return randomFailure(status);
        }

        offset += chunk;
    }

    return core::errors::Result<void>::success();
}

} // namespace keymist::core::uuid::detail
