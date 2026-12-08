#include "ProcessRunner.h"

#include "ProbeSupport.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace keymist::media::probe::detail
{

namespace
{

constexpr std::size_t kReadChunkSize = 8192;

void appendBounded(std::string &destination, const char *data, std::size_t size,
                   std::size_t limit, std::atomic<bool> &truncated)
{
    if (destination.size() >= limit)
    {
        truncated.store(true, std::memory_order_relaxed);
        return;
    }

    const std::size_t available = limit - destination.size();
    const std::size_t take = std::min(available, size);
    destination.append(data, take);

    if (take < size)
    {
        truncated.store(true, std::memory_order_relaxed);
    }
}

bool isAbnormalExitCode(unsigned long code) noexcept
{
    // Windows uses NTSTATUS-style codes (0xC0000000 and above) for abnormal
    // termination. Treat those as crashes rather than ordinary tool failures.
    return code >= 0xC0000000ul;
}

#ifdef _WIN32

class UniqueHandle
{
public:
    UniqueHandle() = default;

    explicit UniqueHandle(HANDLE handle) : handle_(handle)
    {
    }

    ~UniqueHandle()
    {
        reset();
    }

    UniqueHandle(const UniqueHandle &) = delete;
    UniqueHandle &operator=(const UniqueHandle &) = delete;

    UniqueHandle(UniqueHandle &&other) noexcept : handle_(other.handle_)
    {
        other.handle_ = nullptr;
    }

    UniqueHandle &operator=(UniqueHandle &&other) noexcept
    {
        if (this != &other)
        {
            reset();
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }

        return *this;
    }

    void reset(HANDLE handle = nullptr) noexcept
    {
        if (handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE)
        {
            CloseHandle(handle_);
        }

        handle_ = handle;
    }

    [[nodiscard]] HANDLE get() const noexcept
    {
        return handle_;
    }

    [[nodiscard]] bool valid() const noexcept
    {
        return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE;
    }

private:
    HANDLE handle_ = nullptr;
};

std::optional<std::wstring> toWide(std::string_view text)
{
    if (text.empty())
    {
        return std::wstring();
    }

    const int length = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
        static_cast<int>(std::min<std::size_t>(text.size(), 0x7fffffff)), nullptr,
        0);

    if (length <= 0)
    {
        return std::nullopt;
    }

    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                        static_cast<int>(text.size()), result.data(), length);
    return result;
}

std::wstring quoteArgument(const std::wstring &argument)
{
    if (argument.empty())
    {
        return L"\"\"";
    }

    const bool needsQuotes =
        argument.find_first_of(L" \t\n\v\"") != std::wstring::npos;

    if (!needsQuotes)
    {
        return argument;
    }

    std::wstring result;
    result.push_back(L'"');
    std::size_t backslashes = 0;

    for (const wchar_t value : argument)
    {
        if (value == L'\\')
        {
            ++backslashes;
            continue;
        }

        if (value == L'"')
        {
            result.append(backslashes * 2 + 1, L'\\');
            result.push_back(L'"');
            backslashes = 0;
            continue;
        }

        result.append(backslashes, L'\\');
        backslashes = 0;
        result.push_back(value);
    }

    result.append(backslashes * 2, L'\\');
    result.push_back(L'"');
    return result;
}

ProbeFailure processFailure(ProbeFailureKind kind, const ProcessRequest &request,
                            std::string message, std::string detail)
{
    return makeProbeFailure(kind, request.sourcePath, std::move(message),
                            std::move(detail));
}

core::errors::Result<ProcessOutcome, ProbeFailure>
runWindows(const ProcessRequest &request,
           const ProbeCancellationToken &cancellation)
{
    if (request.maxOutputBytes == 0 || request.timeout.count() <= 0)
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::InvalidRequest, request,
                           "Invalid process limits",
                           "timeout and output limit must be positive"));
    }

    const std::wstring executable = request.executable.wstring();

    std::vector<std::wstring> wideArguments;
    wideArguments.reserve(request.arguments.size());

    for (const std::string &argument : request.arguments)
    {
        const std::optional<std::wstring> converted = toWide(argument);

        if (!converted.has_value())
        {
            return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
                processFailure(ProbeFailureKind::InvalidRequest, request,
                               "Invalid process argument",
                               "an argument is not valid UTF-8"));
        }

        wideArguments.push_back(*converted);
    }

    std::wstring commandLine = quoteArgument(executable);

    for (const std::wstring &argument : wideArguments)
    {
        commandLine.push_back(L' ');
        commandLine.append(quoteArgument(argument));
    }

    SECURITY_ATTRIBUTES attributes{};
    attributes.nLength = sizeof(attributes);
    attributes.bInheritHandle = TRUE;
    attributes.lpSecurityDescriptor = nullptr;

    HANDLE stdoutReadRaw = nullptr;
    HANDLE stdoutWriteRaw = nullptr;
    HANDLE stderrReadRaw = nullptr;
    HANDLE stderrWriteRaw = nullptr;
    HANDLE nullReadRaw = nullptr;

    auto closeRaw = [](HANDLE &handle) {
        if (handle != nullptr)
        {
            CloseHandle(handle);
            handle = nullptr;
        }
    };

    if (!CreatePipe(&stdoutReadRaw, &stdoutWriteRaw, &attributes, 0) ||
        !CreatePipe(&stderrReadRaw, &stderrWriteRaw, &attributes, 0))
    {
        const DWORD error = GetLastError();
        closeRaw(stdoutReadRaw);
        closeRaw(stdoutWriteRaw);
        closeRaw(stderrReadRaw);
        closeRaw(stderrWriteRaw);

        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::BackendInitializationFailed,
                           request, "Cannot create process pipes",
                           "Windows error " + std::to_string(error)));
    }

    UniqueHandle stdoutRead(stdoutReadRaw);
    UniqueHandle stdoutWrite(stdoutWriteRaw);
    UniqueHandle stderrRead(stderrReadRaw);
    UniqueHandle stderrWrite(stderrWriteRaw);

    SetHandleInformation(stdoutRead.get(), HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(stderrRead.get(), HANDLE_FLAG_INHERIT, 0);

    nullReadRaw = CreateFileW(L"NUL", GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes,
                              OPEN_EXISTING, 0, nullptr);

    UniqueHandle nullRead(nullReadRaw);

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput =
        nullRead.valid() ? nullRead.get() : GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = stdoutWrite.get();
    startup.hStdError = stderrWrite.get();

    PROCESS_INFORMATION process{};

    std::vector<wchar_t> commandBuffer(commandLine.begin(), commandLine.end());
    commandBuffer.push_back(L'\0');

    const bool hasParent = request.executable.has_parent_path();
    const wchar_t *applicationName = hasParent ? executable.c_str() : nullptr;

    const BOOL created = CreateProcessW(
        applicationName, commandBuffer.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);

    const DWORD createError = GetLastError();

    // The child owns the write ends and the null input now.
    stdoutWrite.reset();
    stderrWrite.reset();
    nullRead.reset();

    if (!created)
    {
        // AccessDenied is reserved for the media file. A process that cannot be
        // started is a backend initialization failure, regardless of whether the
        // cause is a missing executable or a denied executable.
        const ProbeFailureKind kind =
            (createError == ERROR_FILE_NOT_FOUND ||
             createError == ERROR_PATH_NOT_FOUND)
                ? ProbeFailureKind::BackendUnavailable
                : ProbeFailureKind::BackendInitializationFailed;

        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(kind, request, "Cannot start the probe backend",
                           "Windows error " + std::to_string(createError)));
    }

    UniqueHandle processHandle(process.hProcess);
    UniqueHandle threadHandle(process.hThread);

    ProcessOutcome outcome;
    std::atomic<bool> truncated{false};
    std::atomic<int> readersRemaining{2};

    auto readPipe = [&](HANDLE handle, std::string &destination) {
        std::vector<char> buffer(kReadChunkSize);

        for (;;)
        {
            DWORD bytesRead = 0;

            if (!ReadFile(handle, buffer.data(),
                          static_cast<DWORD>(buffer.size()), &bytesRead,
                          nullptr) ||
                bytesRead == 0)
            {
                break;
            }

            appendBounded(destination, buffer.data(), bytesRead,
                          request.maxOutputBytes, truncated);
        }

        readersRemaining.fetch_sub(1, std::memory_order_acq_rel);
    };

    std::thread stdoutThread(readPipe, stdoutRead.get(),
                             std::ref(outcome.standardOutput));
    std::thread stderrThread(readPipe, stderrRead.get(),
                             std::ref(outcome.standardError));

    const auto deadline =
        std::chrono::steady_clock::now() + request.timeout;
    bool forced = false;

    for (;;)
    {
        const DWORD waitResult = WaitForSingleObject(processHandle.get(), 10);

        if (waitResult == WAIT_OBJECT_0)
        {
            break;
        }

        if (cancellation.isCancellationRequested())
        {
            outcome.cancelled = true;
            forced = true;
            break;
        }

        if (truncated.load(std::memory_order_relaxed))
        {
            outcome.truncated = true;
            forced = true;
            break;
        }

        if (std::chrono::steady_clock::now() >= deadline)
        {
            outcome.timedOut = true;
            forced = true;
            break;
        }
    }

    if (forced)
    {
        TerminateProcess(processHandle.get(), 1);
        WaitForSingleObject(processHandle.get(), 5000);
    }

    // Direct children close their pipe ends on exit. Give the reader threads a
    // short grace period, then cancel any synchronous read that a grandchild is
    // still holding open.
    const auto graceDeadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(250);

    while (readersRemaining.load(std::memory_order_acquire) > 0 &&
           std::chrono::steady_clock::now() < graceDeadline)
    {
        Sleep(2);
    }

    if (readersRemaining.load(std::memory_order_acquire) > 0)
    {
        CancelSynchronousIo(stdoutThread.native_handle());
        CancelSynchronousIo(stderrThread.native_handle());
    }

    stdoutThread.join();
    stderrThread.join();

    stdoutRead.reset();
    stderrRead.reset();

    if (outcome.truncated)
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::InvalidOutput, request,
                           "Probe backend output exceeded the limit",
                           "standard output was truncated at " +
                               std::to_string(request.maxOutputBytes) +
                               " bytes"));
    }

    if (outcome.timedOut)
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::BackendTimeout, request,
                           "Probe backend timed out",
                           "timeout was " +
                               std::to_string(request.timeout.count()) +
                               " ms"));
    }

    if (outcome.cancelled)
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::Cancelled, request,
                           "Probe backend was cancelled",
                           "the operation was cancelled"));
    }

    DWORD exitCode = 1;

    if (!GetExitCodeProcess(processHandle.get(), &exitCode))
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::BackendInitializationFailed,
                           request, "Cannot read the backend exit status",
                           "Windows error " + std::to_string(GetLastError())));
    }

    outcome.exitCode = static_cast<int>(exitCode);
    outcome.abnormalTermination = isAbnormalExitCode(exitCode);

    return core::errors::Result<ProcessOutcome, ProbeFailure>::success(
        std::move(outcome));
}

#endif // _WIN32

#ifndef _WIN32

ProbeFailure processFailure(ProbeFailureKind kind, const ProcessRequest &request,
                            std::string message, std::string detail)
{
    return makeProbeFailure(kind, request.sourcePath, std::move(message),
                            std::move(detail));
}

void setNonBlocking(int descriptor)
{
    const int flags = fcntl(descriptor, F_GETFL, 0);

    if (flags >= 0)
    {
        fcntl(descriptor, F_SETFL, flags | O_NONBLOCK);
    }
}

void closeDescriptor(int &descriptor)
{
    if (descriptor >= 0)
    {
        close(descriptor);
        descriptor = -1;
    }
}

void drainDescriptor(int &descriptor, std::string &destination,
                     std::size_t limit, std::atomic<bool> &truncated)
{
    if (descriptor < 0)
    {
        return;
    }

    char buffer[kReadChunkSize];

    for (;;)
    {
        const ssize_t count = read(descriptor, buffer, sizeof(buffer));

        if (count > 0)
        {
            appendBounded(destination, buffer, static_cast<std::size_t>(count),
                          limit, truncated);
            continue;
        }

        if (count == 0)
        {
            closeDescriptor(descriptor);
            return;
        }

        if (errno == EINTR)
        {
            continue;
        }

        if (errno == EAGAIN || errno == EWOULDBLOCK)
        {
            return;
        }

        closeDescriptor(descriptor);
        return;
    }
}

core::errors::Result<ProcessOutcome, ProbeFailure>
runPosix(const ProcessRequest &request,
         const ProbeCancellationToken &cancellation)
{
    if (request.maxOutputBytes == 0 || request.timeout.count() <= 0)
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::InvalidRequest, request,
                           "Invalid process limits",
                           "timeout and output limit must be positive"));
    }

    int stdoutPipe[2] = {-1, -1};
    int stderrPipe[2] = {-1, -1};

    if (pipe(stdoutPipe) != 0 || pipe(stderrPipe) != 0)
    {
        closeDescriptor(stdoutPipe[0]);
        closeDescriptor(stdoutPipe[1]);
        closeDescriptor(stderrPipe[0]);
        closeDescriptor(stderrPipe[1]);

        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::BackendInitializationFailed,
                           request, "Cannot create process pipes",
                           std::strerror(errno)));
    }

    std::vector<std::string> argumentStorage;
    argumentStorage.reserve(request.arguments.size() + 1);
    argumentStorage.push_back(pathToUtf8(request.executable));
    argumentStorage.insert(argumentStorage.end(), request.arguments.begin(),
                           request.arguments.end());

    std::vector<char *> arguments;
    arguments.reserve(argumentStorage.size() + 1);

    for (std::string &argument : argumentStorage)
    {
        arguments.push_back(argument.data());
    }

    arguments.push_back(nullptr);

    const pid_t pid = fork();

    if (pid < 0)
    {
        closeDescriptor(stdoutPipe[0]);
        closeDescriptor(stdoutPipe[1]);
        closeDescriptor(stderrPipe[0]);
        closeDescriptor(stderrPipe[1]);

        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::BackendInitializationFailed,
                           request, "Cannot create the backend process",
                           std::strerror(errno)));
    }

    if (pid == 0)
    {
        const int nullDescriptor = open("/dev/null", O_RDONLY);

        if (nullDescriptor >= 0)
        {
            dup2(nullDescriptor, STDIN_FILENO);
        }

        dup2(stdoutPipe[1], STDOUT_FILENO);
        dup2(stderrPipe[1], STDERR_FILENO);

        close(stdoutPipe[0]);
        close(stdoutPipe[1]);
        close(stderrPipe[0]);
        close(stderrPipe[1]);

        if (nullDescriptor >= 0)
        {
            close(nullDescriptor);
        }

        if (argumentStorage.front().find('/') == std::string::npos)
        {
            execvp(arguments[0], arguments.data());
        }
        else
        {
            execv(arguments[0], arguments.data());
        }

        const char message[] = "Cannot execute the probe backend\n";
        const ssize_t ignored = write(STDERR_FILENO, message, sizeof(message) - 1);
        (void)ignored;
        _exit(127);
    }

    closeDescriptor(stdoutPipe[1]);
    closeDescriptor(stderrPipe[1]);

    setNonBlocking(stdoutPipe[0]);
    setNonBlocking(stderrPipe[0]);

    ProcessOutcome outcome;
    std::atomic<bool> truncated{false};

    bool childExited = false;
    bool forced = false;
    int status = 0;

    const auto deadline = std::chrono::steady_clock::now() + request.timeout;

    while (!childExited || stdoutPipe[0] >= 0 || stderrPipe[0] >= 0)
    {
        pollfd descriptors[2]{};
        nfds_t count = 0;

        if (stdoutPipe[0] >= 0)
        {
            descriptors[count].fd = stdoutPipe[0];
            descriptors[count].events = POLLIN;
            ++count;
        }

        if (stderrPipe[0] >= 0)
        {
            descriptors[count].fd = stderrPipe[0];
            descriptors[count].events = POLLIN;
            ++count;
        }

        if (count > 0)
        {
            const int pollResult = poll(descriptors, count, 10);

            if (pollResult > 0)
            {
                drainDescriptor(stdoutPipe[0], outcome.standardOutput,
                                request.maxOutputBytes, truncated);
                drainDescriptor(stderrPipe[0], outcome.standardError,
                                request.maxOutputBytes, truncated);
            }
        }
        else
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        if (!childExited)
        {
            const pid_t result = waitpid(pid, &status, WNOHANG);

            if (result == pid)
            {
                childExited = true;
            }
            else if (result < 0 && errno != EINTR)
            {
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
                childExited = true;
                forced = true;
            }
        }

        if (!childExited)
        {
            if (cancellation.isCancellationRequested())
            {
                outcome.cancelled = true;
                forced = true;
            }
            else if (truncated.load(std::memory_order_relaxed))
            {
                outcome.truncated = true;
                forced = true;
            }
            else if (std::chrono::steady_clock::now() >= deadline)
            {
                outcome.timedOut = true;
                forced = true;
            }

            if (forced)
            {
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
                childExited = true;
            }
        }
    }

    closeDescriptor(stdoutPipe[0]);
    closeDescriptor(stderrPipe[0]);

    if (outcome.truncated)
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::InvalidOutput, request,
                           "Probe backend output exceeded the limit",
                           "standard output was truncated at " +
                               std::to_string(request.maxOutputBytes) +
                               " bytes"));
    }

    if (outcome.timedOut)
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::BackendTimeout, request,
                           "Probe backend timed out",
                           "timeout was " +
                               std::to_string(request.timeout.count()) +
                               " ms"));
    }

    if (outcome.cancelled)
    {
        return core::errors::Result<ProcessOutcome, ProbeFailure>::failure(
            processFailure(ProbeFailureKind::Cancelled, request,
                           "Probe backend was cancelled",
                           "the operation was cancelled"));
    }

    if (WIFEXITED(status))
    {
        outcome.exitCode = WEXITSTATUS(status);
    }
    else if (WIFSIGNALED(status))
    {
        outcome.exitCode = 1;
        outcome.abnormalTermination = true;
    }
    else
    {
        outcome.exitCode = 1;
    }

    return core::errors::Result<ProcessOutcome, ProbeFailure>::success(
        std::move(outcome));
}

#endif // !_WIN32

} // namespace

core::errors::Result<ProcessOutcome, ProbeFailure>
runProcess(const ProcessRequest &request,
           const ProbeCancellationToken &cancellation)
{
#ifdef _WIN32
    return runWindows(request, cancellation);
#else
    return runPosix(request, cancellation);
#endif
}

} // namespace keymist::media::probe::detail
