#include "TestExecutable.h"

#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace keymist::media::tests
{

const std::filesystem::path &testExecutablePath()
{
    static const std::filesystem::path path = [] {
#ifdef _WIN32
        std::wstring buffer(32768, L'\0');
        const DWORD length =
            ::GetModuleFileNameW(nullptr, buffer.data(),
                                 static_cast<DWORD>(buffer.size()));

        if (length == 0 || length >= buffer.size())
        {
            return std::filesystem::path();
        }

        buffer.resize(length);
        return std::filesystem::path(buffer);
#else
        std::error_code error;
        const std::filesystem::path resolved =
            std::filesystem::read_symlink("/proc/self/exe", error);

        if (!error)
        {
            return resolved;
        }

        return std::filesystem::path();
#endif
    }();

    return path;
}

} // namespace keymist::media::tests
