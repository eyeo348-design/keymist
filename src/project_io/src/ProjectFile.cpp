#include "keymist/project_io/ProjectFile.h"

#include "ProjectIoError.h"

#include <chrono>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <ios>
#include <string>
#include <system_error>
#include <utility>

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
#endif

namespace keymist::project_io
{

namespace
{

core::errors::ErrorCode mapFileSystemError(const std::error_code &error,
                                           bool reading) noexcept
{
    if (error == std::errc::no_such_file_or_directory ||
        error == std::errc::not_a_directory)
    {
        return core::errors::ErrorCode::FileNotFound;
    }

    if (error == std::errc::permission_denied ||
        error == std::errc::operation_not_permitted)
    {
        return core::errors::ErrorCode::FileAccessDenied;
    }

    return reading ? core::errors::ErrorCode::FileReadFailed
                   : core::errors::ErrorCode::FileWriteFailed;
}

core::errors::Result<std::string> readFileBytes(
    const std::filesystem::path &path)
{
    std::error_code statusError;
    const std::filesystem::file_status status =
        std::filesystem::status(path, statusError);

    if (statusError == std::errc::no_such_file_or_directory)
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::FileNotFound, "Project file not found",
            "no file exists at the requested path"));
    }

    if (statusError)
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            mapFileSystemError(statusError, true),
            "Cannot inspect project file", statusError.message()));
    }

    if (!std::filesystem::exists(status))
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::FileNotFound, "Project file not found",
            "no file exists at the requested path"));
    }

    if (std::filesystem::is_directory(status))
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::FileReadFailed,
            "Cannot read project file", "the path is a directory"));
    }

    std::error_code sizeError;
    const std::uintmax_t fileSize =
        std::filesystem::file_size(path, sizeError);

    if (sizeError)
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            mapFileSystemError(sizeError, true),
            "Cannot determine project file size", sizeError.message()));
    }

    if (fileSize > kMaxProjectFileBytes)
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::ProjectFileTooLarge,
            "Project file is too large",
            "the file exceeds the accepted size limit of " +
                std::to_string(kMaxProjectFileBytes) + " bytes"));
    }

    std::ifstream stream(path, std::ios::binary);

    if (!stream)
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::FileReadFailed,
            "Cannot read project file", "the file could not be opened"));
    }

    std::string content(static_cast<std::size_t>(fileSize), '\0');
    stream.read(content.data(), static_cast<std::streamsize>(content.size()));

    if (!stream && !stream.eof())
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::FileReadFailed,
            "Cannot read project file", "reading the file failed"));
    }

    if (static_cast<std::uintmax_t>(stream.gcount()) != fileSize)
    {
        return core::errors::Result<std::string>::failure(detail::ioError(
            core::errors::ErrorCode::FileReadFailed,
            "Cannot read project file",
            "the file changed while it was being read"));
    }

    return core::errors::Result<std::string>::success(std::move(content));
}

std::filesystem::path makeTemporaryPath(
    const std::filesystem::path &destination)
{
    const std::uint64_t stamp = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());

    for (std::uint64_t attempt = 0; attempt < 1024; ++attempt)
    {
        std::filesystem::path candidate = destination;
        candidate += ".tmp-";
        candidate += std::to_string(stamp);
        candidate += "-";
        candidate += std::to_string(attempt);

        std::error_code existsError;
        const bool exists = std::filesystem::exists(candidate, existsError);

        if (!existsError && !exists)
        {
            return candidate;
        }
    }

    // The caller reports the failure; returning the last candidate keeps the
    // function total without throwing.
    std::filesystem::path fallback = destination;
    fallback += ".tmp-fallback";
    return fallback;
}

core::errors::Result<void> verifyFileBytes(
    const std::filesystem::path &path, const std::string &expected)
{
    std::ifstream stream(path, std::ios::binary);

    if (!stream)
    {
        return core::errors::Result<void>::failure(detail::ioError(
            core::errors::ErrorCode::FileWriteFailed,
            "Cannot verify temporary project file",
            "the temporary file could not be reopened"));
    }

    std::string actual(expected.size(), '\0');
    stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));

    if (!stream && !stream.eof())
    {
        return core::errors::Result<void>::failure(detail::ioError(
            core::errors::ErrorCode::FileWriteFailed,
            "Cannot verify temporary project file",
            "reading the temporary file failed"));
    }

    if (static_cast<std::size_t>(stream.gcount()) != expected.size() ||
        actual != expected)
    {
        return core::errors::Result<void>::failure(detail::ioError(
            core::errors::ErrorCode::FileWriteFailed,
            "Cannot verify temporary project file",
            "the written content does not match the serialized project"));
    }

    return core::errors::Result<void>::success();
}

core::errors::Result<void> replaceFileAtomically(
    const std::filesystem::path &temporary,
    const std::filesystem::path &destination)
{
#ifdef _WIN32
    if (MoveFileExW(temporary.c_str(), destination.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0)
    {
        return core::errors::Result<void>::success();
    }

    const DWORD error = GetLastError();
    const std::string detail =
        "replacing the previous project file failed (Windows error " +
        std::to_string(static_cast<unsigned long>(error)) + ")";

    if (error == ERROR_ACCESS_DENIED || error == ERROR_WRITE_PROTECT)
    {
        return core::errors::Result<void>::failure(detail::ioError(
            core::errors::ErrorCode::FileAccessDenied,
            "Cannot replace project file", detail));
    }

    return core::errors::Result<void>::failure(detail::ioError(
        core::errors::ErrorCode::FileWriteFailed, "Cannot replace project file",
        detail));
#else
    if (std::rename(temporary.c_str(), destination.c_str()) == 0)
    {
        return core::errors::Result<void>::success();
    }

    const int error = errno;
    const std::string detail =
        "replacing the previous project file failed: " +
        std::generic_category().message(error);

    if (error == EACCES || error == EPERM)
    {
        return core::errors::Result<void>::failure(detail::ioError(
            core::errors::ErrorCode::FileAccessDenied,
            "Cannot replace project file", detail));
    }

    return core::errors::Result<void>::failure(detail::ioError(
        core::errors::ErrorCode::FileWriteFailed, "Cannot replace project file",
        detail));
#endif
}

} // namespace

std::filesystem::path resolveMediaPath(const std::filesystem::path &storedPath,
                                      const std::filesystem::path &projectFilePath)
{
    if (storedPath.empty())
    {
        return {};
    }

    if (storedPath.is_absolute())
    {
        return storedPath.lexically_normal();
    }

    const std::filesystem::path directory =
        projectFilePath.parent_path();

    if (directory.empty())
    {
        return storedPath.lexically_normal();
    }

    return (directory / storedPath).lexically_normal();
}

core::errors::Result<ProjectLoadResult>
loadProject(const std::filesystem::path &path)
{
    const auto bytes = readFileBytes(path);

    if (!bytes)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            bytes.error().withContext("loading project"));
    }

    auto result = deserializeProject(std::string_view(bytes.value()));

    if (!result)
    {
        return core::errors::Result<ProjectLoadResult>::failure(
            result.error().withContext("loading project"));
    }

    return result;
}

core::errors::Result<void>
saveProject(const project::ProjectDocument &project,
            const std::filesystem::path &path)
{
    if (path.empty() || path.filename().empty())
    {
        return core::errors::Result<void>::failure(detail::ioError(
            core::errors::ErrorCode::InvalidArgument,
            "Cannot save project", "the destination path is empty"));
    }

    const auto serialized = serializeProject(project);

    if (!serialized)
    {
        return core::errors::Result<void>::failure(
            serialized.error().withContext("saving project"));
    }

    const std::string &content = serialized.value();
    const std::filesystem::path directory = path.parent_path();

    if (!directory.empty())
    {
        std::error_code statusError;
        const std::filesystem::file_status status =
            std::filesystem::status(directory, statusError);

        if (statusError || !std::filesystem::exists(status))
        {
            return core::errors::Result<void>::failure(detail::ioError(
                core::errors::ErrorCode::FileWriteFailed,
                "Cannot save project",
                "the destination directory does not exist"));
        }

        if (!std::filesystem::is_directory(status))
        {
            return core::errors::Result<void>::failure(detail::ioError(
                core::errors::ErrorCode::FileWriteFailed,
                "Cannot save project",
                "the destination parent is not a directory"));
        }
    }

    std::error_code destinationError;
    const std::filesystem::file_status destinationStatus =
        std::filesystem::status(path, destinationError);

    if (!destinationError && std::filesystem::is_directory(destinationStatus))
    {
        return core::errors::Result<void>::failure(detail::ioError(
            core::errors::ErrorCode::FileWriteFailed,
            "Cannot save project", "the destination path is a directory"));
    }

    const std::filesystem::path temporary = makeTemporaryPath(path);

    {
        std::ofstream stream(temporary,
                             std::ios::binary | std::ios::out |
                                 std::ios::trunc);

        if (!stream)
        {
            return core::errors::Result<void>::failure(detail::ioError(
                core::errors::ErrorCode::FileWriteFailed,
                "Cannot save project",
                "the temporary file could not be created in the destination "
                "directory"));
        }

        stream.write(content.data(),
                     static_cast<std::streamsize>(content.size()));
        stream.flush();

        if (!stream)
        {
            stream.close();
            std::error_code removeError;
            std::filesystem::remove(temporary, removeError);

            return core::errors::Result<void>::failure(detail::ioError(
                core::errors::ErrorCode::FileWriteFailed,
                "Cannot save project",
                "writing or flushing the temporary file failed"));
        }

        stream.close();

        if (!stream)
        {
            std::error_code removeError;
            std::filesystem::remove(temporary, removeError);

            return core::errors::Result<void>::failure(detail::ioError(
                core::errors::ErrorCode::FileWriteFailed,
                "Cannot save project",
                "closing the temporary file failed"));
        }
    }

    const auto verified = verifyFileBytes(temporary, content);

    if (!verified)
    {
        std::error_code removeError;
        std::filesystem::remove(temporary, removeError);
        return core::errors::Result<void>::failure(
            verified.error().withContext("saving project"));
    }

    const auto replaced = replaceFileAtomically(temporary, path);

    if (!replaced)
    {
        std::error_code removeError;
        std::filesystem::remove(temporary, removeError);
        return core::errors::Result<void>::failure(
            replaced.error().withContext("saving project"));
    }

    return core::errors::Result<void>::success();
}

} // namespace keymist::project_io
