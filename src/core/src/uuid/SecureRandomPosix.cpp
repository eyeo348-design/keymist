#include "SecureRandom.h"

#include "keymist/core/errors/Error.h"

#include <cerrno>
#include <cstddef>
#include <fcntl.h>
#include <string>
#include <unistd.h>
#include <utility>

#if defined(__linux__)
#include <sys/random.h>
#endif

namespace keymist::core::uuid::detail
{

namespace
{

core::errors::Result<void> randomFailure(std::string detail)
{
    return core::errors::Result<void>::failure(
        core::errors::makeError(
            core::errors::ErrorCode::ResourceUnavailable,
            core::errors::ErrorCategory::Core,
            "Secure random number generation failed")
            .withModule("core.uuid")
            .withDetail(std::move(detail)));
}

// Device fallback for systems without getrandom(). /dev/urandom is a kernel
// CSPRNG; it is not a weak source, and it is never used as a substitute for
// user-space pseudo-random generators.
core::errors::Result<void> fillFromDevice(std::span<std::uint8_t> buffer)
{
    int flags = O_RDONLY;
#if defined(O_CLOEXEC)
    flags |= O_CLOEXEC;
#endif

    int descriptor = -1;

    do
    {
        descriptor = ::open("/dev/urandom", flags);
    } while (descriptor < 0 && errno == EINTR);

    if (descriptor < 0)
    {
        return randomFailure("open /dev/urandom failed with errno " +
                             std::to_string(errno));
    }

    std::size_t offset = 0;

    while (offset < buffer.size())
    {
        const ssize_t count =
            ::read(descriptor, buffer.data() + offset, buffer.size() - offset);

        if (count < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }

            const int savedError = errno;
            ::close(descriptor);
            return randomFailure("read /dev/urandom failed with errno " +
                                 std::to_string(savedError));
        }

        if (count == 0)
        {
            ::close(descriptor);
            return randomFailure("read /dev/urandom returned end of file");
        }

        offset += static_cast<std::size_t>(count);
    }

    ::close(descriptor);
    return core::errors::Result<void>::success();
}

} // namespace

core::errors::Result<void> fillSecureRandom(std::span<std::uint8_t> buffer)
{
#if defined(__linux__)
    std::size_t offset = 0;

    while (offset < buffer.size())
    {
        const ssize_t count =
            ::getrandom(buffer.data() + offset, buffer.size() - offset, 0);

        if (count < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }

            if (errno == ENOSYS)
            {
                return fillFromDevice(buffer);
            }

            return randomFailure("getrandom failed with errno " +
                                 std::to_string(errno));
        }

        if (count == 0)
        {
            return randomFailure("getrandom returned zero bytes");
        }

        offset += static_cast<std::size_t>(count);
    }

    return core::errors::Result<void>::success();
#else
    return fillFromDevice(buffer);
#endif
}

} // namespace keymist::core::uuid::detail
