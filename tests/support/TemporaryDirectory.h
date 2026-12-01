#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace keymist::test
{

// A unique directory under the operating system's temporary directory.
//
// The directory is removed recursively when the object is destroyed, including
// when a test fails through an assertion that unwinds the stack. Tests must use
// this instead of the real Keymist application directories so they never touch
// developer data and can run in any order.
class TemporaryDirectory
{
public:
    explicit TemporaryDirectory(std::string_view prefix = "keymist-test")
    {
        static std::atomic<unsigned long long> counter{0};

        const auto unique =
            std::to_string(++counter) + "-" +
            std::to_string(std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count());

        path_ = std::filesystem::temp_directory_path() /
                (std::string(prefix) + "-" + unique);

        std::error_code error;
        std::filesystem::create_directories(path_, error);

        if (error)
        {
            throw std::runtime_error("Cannot create temporary directory '" +
                                     path_.string() + "': " + error.message());
        }
    }

    ~TemporaryDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    TemporaryDirectory(const TemporaryDirectory &) = delete;
    TemporaryDirectory &operator=(const TemporaryDirectory &) = delete;
    TemporaryDirectory(TemporaryDirectory &&) = delete;
    TemporaryDirectory &operator=(TemporaryDirectory &&) = delete;

    [[nodiscard]] const std::filesystem::path &path() const noexcept
    {
        return path_;
    }

    [[nodiscard]] std::filesystem::path
    operator/(std::string_view child) const
    {
        return path_ / child;
    }

private:
    std::filesystem::path path_;
};

} // namespace keymist::test
