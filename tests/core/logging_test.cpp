#include "keymist/core/logging/Logger.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{

using keymist::core::logging::LogConfig;
using keymist::core::logging::LogLevel;
using keymist::core::logging::Logger;
using keymist::core::logging::toString;

int g_failures = 0;

void reportFailure(const char *expression, const char *file, int line)
{
    std::fprintf(stderr, "CHECK failed: %s (%s:%d)\n", expression, file, line);
    ++g_failures;
}

#define CHECK(condition)                                                         \
    do                                                                           \
    {                                                                            \
        if (!(condition))                                                        \
        {                                                                        \
            reportFailure(#condition, __FILE__, __LINE__);                       \
        }                                                                        \
    } while (false)

#define CHECK_EQ(actual, expected)                                               \
    do                                                                           \
    {                                                                            \
        const auto &keymist_actual = (actual);                                   \
        const auto &keymist_expected = (expected);                               \
        if (!(keymist_actual == keymist_expected))                               \
        {                                                                        \
            std::fprintf(stderr, "CHECK_EQ failed: %s == %s (%s:%d)\n",          \
                         #actual, #expected, __FILE__, __LINE__);                \
            std::cerr << "  actual:   " << keymist_actual << '\n';               \
            std::cerr << "  expected: " << keymist_expected << '\n';             \
            ++g_failures;                                                        \
        }                                                                        \
    } while (false)

class TempDir
{
public:
    explicit TempDir(std::string_view name)
    {
        static std::atomic<unsigned> counter{0};
        const auto unique =
            std::to_string(++counter) + "-" +
            std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count());

        path_ = std::filesystem::temp_directory_path() /
                ("keymist-logging-test-" + std::string(name) + "-" + unique);

        std::error_code ec;
        std::filesystem::create_directories(path_, ec);

        if (ec)
        {
            std::fprintf(stderr, "cannot create temporary directory: %s\n",
                         ec.message().c_str());
        }
    }

    ~TempDir()
    {
        Logger::instance().shutdown();

        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    TempDir(const TempDir &) = delete;
    TempDir &operator=(const TempDir &) = delete;

    [[nodiscard]] const std::filesystem::path &path() const noexcept
    {
        return path_;
    }

private:
    std::filesystem::path path_;
};

class ConsoleCapture
{
public:
    ConsoleCapture()
        : oldOut_(std::cout.rdbuf(out_.rdbuf())),
          oldErr_(std::cerr.rdbuf(err_.rdbuf()))
    {
    }

    ~ConsoleCapture()
    {
        std::cout.rdbuf(oldOut_);
        std::cerr.rdbuf(oldErr_);
    }

    ConsoleCapture(const ConsoleCapture &) = delete;
    ConsoleCapture &operator=(const ConsoleCapture &) = delete;

    [[nodiscard]] std::string out() const
    {
        return out_.str();
    }

    [[nodiscard]] std::string err() const
    {
        return err_.str();
    }

private:
    std::ostringstream out_;
    std::ostringstream err_;
    std::streambuf *oldOut_;
    std::streambuf *oldErr_;
};

LogConfig baseConfig(const std::filesystem::path &directory)
{
    LogConfig config;
    config.minimumLevel = LogLevel::Trace;
    config.consoleEnabled = false;
    config.fileEnabled = true;
    config.colorsEnabled = false;
    config.maxFileSizeBytes = 5 * 1024 * 1024;
    config.maxArchivedFiles = 3;
    config.logDirectory = directory;
    config.logFileName = "keymist.log";
    return config;
}

std::string readFile(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::in | std::ios::binary);

    if (!stream)
    {
        return {};
    }

    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

bool contains(std::string_view text, std::string_view needle)
{
    return text.find(needle) != std::string_view::npos;
}

std::size_t countOccurrences(std::string_view text, std::string_view needle)
{
    std::size_t count = 0;
    std::size_t position = 0;

    while ((position = text.find(needle, position)) != std::string_view::npos)
    {
        ++count;
        position += needle.size();
    }

    return count;
}

std::size_t lineCount(std::string_view text)
{
    return countOccurrences(text, "\n");
}

std::uintmax_t fileSizeOrZero(const std::filesystem::path &path)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    return ec ? 0 : size;
}

std::vector<std::string_view> splitLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    std::size_t start = 0;

    while (start < text.size())
    {
        const auto end = text.find('\n', start);

        if (end == std::string_view::npos)
        {
            lines.push_back(text.substr(start));
            break;
        }

        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }

    return lines;
}

// YYYY-MM-DD HH:MM:SS.mmm
bool isTimestamp(std::string_view value)
{
    constexpr std::string_view pattern = "dddd-dd-dd dd:dd:dd.ddd";

    if (value.size() < pattern.size())
    {
        return false;
    }

    for (std::size_t i = 0; i < pattern.size(); ++i)
    {
        if (pattern[i] == 'd')
        {
            if (value[i] < '0' || value[i] > '9')
            {
                return false;
            }
        }
        else if (value[i] != pattern[i])
        {
            return false;
        }
    }

    return true;
}

void logFromHelper()
{
    KEYMIST_LOG_INFO("source-location-message");
}

void testLevelLabels()
{
    CHECK_EQ(toString(LogLevel::Trace), "TRACE");
    CHECK_EQ(toString(LogLevel::Debug), "DEBUG");
    CHECK_EQ(toString(LogLevel::Info), "INFO");
    CHECK_EQ(toString(LogLevel::Warn), "WARN");
    CHECK_EQ(toString(LogLevel::Error), "ERROR");
    CHECK_EQ(toString(LogLevel::Critical), "CRITICAL");
}

void testLevelFiltering()
{
    TempDir directory("filtering");
    auto config = baseConfig(directory.path());
    config.minimumLevel = LogLevel::Warn;

    CHECK(Logger::instance().initialize(config));

    KEYMIST_LOG_TRACE("trace-message");
    KEYMIST_LOG_DEBUG("debug-message");
    KEYMIST_LOG_INFO("info-message");
    KEYMIST_LOG_WARN("warn-message");
    KEYMIST_LOG_ERROR("error-message");
    KEYMIST_LOG_CRITICAL("critical-message");

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");

    CHECK(!contains(text, "trace-message"));
    CHECK(!contains(text, "debug-message"));
    CHECK(!contains(text, "info-message"));
    CHECK(contains(text, "warn-message"));
    CHECK(contains(text, "error-message"));
    CHECK(contains(text, "critical-message"));
    CHECK_EQ(lineCount(text), std::size_t{3});
}

void testSeverityLabels()
{
    TempDir directory("labels");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    KEYMIST_LOG_TRACE("trace-label");
    KEYMIST_LOG_DEBUG("debug-label");
    KEYMIST_LOG_INFO("info-label");
    KEYMIST_LOG_WARN("warn-label");
    KEYMIST_LOG_ERROR("error-label");
    KEYMIST_LOG_CRITICAL("critical-label");

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");

    CHECK(contains(text, "[TRACE]"));
    CHECK(contains(text, "[DEBUG]"));
    CHECK(contains(text, "[INFO]"));
    CHECK(contains(text, "[WARN]"));
    CHECK(contains(text, "[ERROR]"));
    CHECK(contains(text, "[CRITICAL]"));
}

void testFormatting()
{
    TempDir directory("formatting");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    const int value = 7;

    KEYMIST_LOG_INFO("int={} text={} bool={} float={} escaped={{}}", 42,
                     std::string_view("hello"), true, 3.5);
    KEYMIST_LOG_INFO("ptr={} null={}", &value, nullptr);
    KEYMIST_LOG_INFO("missing={} {}", 1);
    KEYMIST_LOG_INFO("extra", 1, 2);

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");

    CHECK(contains(text, "int=42 text=hello bool=true float=3.5 escaped={}"));
    CHECK(contains(text, "ptr=0x"));
    CHECK(contains(text, "null=nullptr"));
    CHECK(contains(text, "<missing argument>"));
    CHECK(contains(text, "[extra arguments: 1 2]"));
}

void testTimestamp()
{
    TempDir directory("timestamp");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    KEYMIST_LOG_INFO("timestamp-message");

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");
    CHECK(isTimestamp(text));
}

void testSourceLocation()
{
    TempDir directory("source");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    logFromHelper();

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");

    CHECK(contains(text, "source-location-message"));
    CHECK(contains(text, "logging_test.cpp"));
    CHECK(contains(text, "logFromHelper"));
}

void testThreadSafety()
{
    TempDir directory("threads");
    auto config = baseConfig(directory.path());
    config.maxFileSizeBytes = 16 * 1024 * 1024;
    CHECK(Logger::instance().initialize(config));

    constexpr int threadCount = 8;
    constexpr int messageCount = 100;

    std::vector<std::thread> threads;
    threads.reserve(threadCount);

    for (int thread = 0; thread < threadCount; ++thread)
    {
        threads.emplace_back([thread] {
            for (int message = 0; message < messageCount; ++message)
            {
                KEYMIST_LOG_INFO("thread={} message={}", thread, message);
            }
        });
    }

    for (auto &thread : threads)
    {
        thread.join();
    }

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");
    const auto expected = static_cast<std::size_t>(threadCount * messageCount);

    CHECK_EQ(lineCount(text), expected);
    CHECK_EQ(countOccurrences(text, "[INFO]"), expected);
    CHECK_EQ(countOccurrences(text, "thread="), expected);

    for (const auto line : splitLines(text))
    {
        CHECK(isTimestamp(line));
        CHECK_EQ(countOccurrences(line, "[INFO]"), std::size_t{1});
    }
}

void testFileCreation()
{
    TempDir directory("creation");
    auto config = baseConfig(directory.path() / "nested" / "logs");

    CHECK(Logger::instance().initialize(config));
    KEYMIST_LOG_INFO("nested-message");
    Logger::instance().shutdown();

    const auto path = config.logDirectory / "keymist.log";
    CHECK(std::filesystem::exists(path));
    CHECK(contains(readFile(path), "nested-message"));
}

void testRotation()
{
    TempDir directory("rotation");
    auto config = baseConfig(directory.path());
    config.maxFileSizeBytes = 512;
    config.maxArchivedFiles = 2;

    CHECK(Logger::instance().initialize(config));

    for (int index = 0; index < 100; ++index)
    {
        KEYMIST_LOG_INFO("rotation-line-{} padding padding padding padding",
                         index);
    }

    Logger::instance().shutdown();

    const auto base = directory.path() / "keymist.log";
    const auto first = directory.path() / "keymist.log.1";
    const auto second = directory.path() / "keymist.log.2";
    const auto third = directory.path() / "keymist.log.3";

    CHECK(std::filesystem::exists(base));
    CHECK(std::filesystem::exists(first));
    CHECK(std::filesystem::exists(second));
    CHECK(!std::filesystem::exists(third));

    CHECK(fileSizeOrZero(base) > 0);
    CHECK(fileSizeOrZero(base) <= 512);
    CHECK(fileSizeOrZero(first) > 0);
    CHECK(fileSizeOrZero(first) <= 512);
    CHECK(fileSizeOrZero(second) > 0);
    CHECK(fileSizeOrZero(second) <= 512);

    CHECK(contains(readFile(base), "rotation-line-99 "));
    CHECK(contains(readFile(first), "rotation-line-"));
}

void testInvalidDirectory()
{
    TempDir directory("invalid");
    const auto blocker = directory.path() / "blocker";
    std::ofstream(blocker) << "not a directory";

    auto config = baseConfig(blocker);
    config.consoleEnabled = true;
    config.colorsEnabled = false;

    ConsoleCapture capture;

    CHECK(!Logger::instance().initialize(config));
    CHECK(!Logger::instance().isFileEnabled());

    KEYMIST_LOG_ERROR("fallback-message");
    Logger::instance().shutdown();

    CHECK(contains(capture.err(), "fallback-message"));
}

void testConfigurationChanges()
{
    TempDir directory("configuration");
    auto config = baseConfig(directory.path());
    config.minimumLevel = LogLevel::Info;

    CHECK(Logger::instance().initialize(config));

    KEYMIST_LOG_DEBUG("before-change");
    Logger::instance().setMinimumLevel(LogLevel::Debug);
    CHECK(Logger::instance().minimumLevel() == LogLevel::Debug);
    KEYMIST_LOG_DEBUG("after-change");

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");

    CHECK(!contains(text, "before-change"));
    CHECK(contains(text, "after-change"));
}

void testConsoleOutput()
{
    TempDir directory("console");
    auto config = baseConfig(directory.path());
    config.consoleEnabled = true;
    config.fileEnabled = false;
    config.colorsEnabled = false;

    ConsoleCapture capture;

    CHECK(Logger::instance().initialize(config));

    KEYMIST_LOG_INFO("console-info");
    KEYMIST_LOG_ERROR("console-error");

    Logger::instance().shutdown();

    const auto out = capture.out();
    const auto err = capture.err();

    CHECK(contains(out, "[INFO]"));
    CHECK(contains(out, "console-info"));
    CHECK(isTimestamp(out));

    CHECK(contains(err, "[ERROR]"));
    CHECK(contains(err, "console-error"));
    CHECK(isTimestamp(err));
}

void testFileDisabled()
{
    TempDir directory("file-disabled");
    auto config = baseConfig(directory.path());
    config.consoleEnabled = false;
    config.fileEnabled = false;

    CHECK(Logger::instance().initialize(config));
    KEYMIST_LOG_INFO("dropped-message");
    Logger::instance().shutdown();

    CHECK(!std::filesystem::exists(directory.path() / "keymist.log"));
}

void testLogFileNameSanitization()
{
    TempDir directory("sanitize");
    auto config = baseConfig(directory.path());

    const auto escapedName =
        directory.path().filename().string() + "-escape.log";
    config.logFileName =
        (std::filesystem::path("..") / escapedName).string();

    CHECK(Logger::instance().initialize(config));
    KEYMIST_LOG_INFO("sanitized-message");
    Logger::instance().shutdown();

    CHECK(std::filesystem::exists(directory.path() / escapedName));
    CHECK(!std::filesystem::exists(directory.path().parent_path() /
                                   escapedName));
}

void runTest(const char *name, void (*test)())
{
    std::fprintf(stderr, "running %s...\n", name);
    std::fflush(stderr);
    test();
    std::fprintf(stderr, "finished %s\n", name);
    std::fflush(stderr);
}

} // namespace

int main()
{
    std::printf("Keymist logging tests\n\n");

    runTest("level labels", testLevelLabels);
    runTest("level filtering", testLevelFiltering);
    runTest("severity labels", testSeverityLabels);
    runTest("formatting", testFormatting);
    runTest("timestamp", testTimestamp);
    runTest("source location", testSourceLocation);
    runTest("thread safety", testThreadSafety);
    runTest("file creation", testFileCreation);
    runTest("rotation", testRotation);
    runTest("invalid directory", testInvalidDirectory);
    runTest("configuration changes", testConfigurationChanges);
    runTest("console output", testConsoleOutput);
    runTest("file disabled", testFileDisabled);
    runTest("log file name sanitization", testLogFileNameSanitization);

    if (g_failures == 0)
    {
        std::printf("\nAll logging tests passed.\n");
        return 0;
    }

    std::printf("\n%d logging test check(s) failed.\n", g_failures);
    return 1;
}
