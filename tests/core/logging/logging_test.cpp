#include "keymist/core/logging/Logger.h"

#include "TestHelpers.h"
#include "TemporaryDirectory.h"

#include <gtest/gtest.h>

#include <cstdint>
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
using keymist::core::logging::isAtLeast;
using keymist::core::logging::isValidLogLevel;
using keymist::core::logging::kDefaultMaxArchivedLogFiles;
using keymist::core::logging::kDefaultMaxLogFileSizeBytes;
using keymist::core::logging::kMaxArchivedLogFilesLimit;
using keymist::core::logging::toString;
using keymist::test::TemporaryDirectory;
using keymist::test::contains;
using keymist::test::countOccurrences;
using keymist::test::lineCount;
using keymist::test::readFile;

LogConfig makeConfig(const std::filesystem::path &directory)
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

// Captures std::cout and std::cerr for the lifetime of the object. The logger
// writes console output through these streams.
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

void logFromHelper()
{
    KEYMIST_LOG_INFO("source-location-message");
}

// Every test starts with its own temporary directory and shuts the logger down
// on exit, so no test depends on another test's configuration or files.
class LoggingTests : public ::testing::Test
{
protected:
    void TearDown() override
    {
        Logger::instance().shutdown();
    }

    [[nodiscard]] LogConfig config() const
    {
        return makeConfig(directory_.path());
    }

    TemporaryDirectory directory_{"keymist-logging-test"};
};

TEST(LogLevelTests, ProvidesStableLabels)
{
    EXPECT_EQ(toString(LogLevel::Trace), "TRACE");
    EXPECT_EQ(toString(LogLevel::Debug), "DEBUG");
    EXPECT_EQ(toString(LogLevel::Info), "INFO");
    EXPECT_EQ(toString(LogLevel::Warn), "WARN");
    EXPECT_EQ(toString(LogLevel::Error), "ERROR");
    EXPECT_EQ(toString(LogLevel::Critical), "CRITICAL");
}

TEST(LogLevelTests, ComparesAndValidatesLevels)
{
    EXPECT_TRUE(isAtLeast(LogLevel::Error, LogLevel::Warn));
    EXPECT_FALSE(isAtLeast(LogLevel::Debug, LogLevel::Info));
    EXPECT_TRUE(isAtLeast(LogLevel::Info, LogLevel::Info));

    EXPECT_TRUE(isValidLogLevel(LogLevel::Trace));
    EXPECT_TRUE(isValidLogLevel(LogLevel::Critical));
    EXPECT_FALSE(isValidLogLevel(static_cast<LogLevel>(999)));
}

TEST(LogConfigTests, ReplacesInvalidValuesWithDefaults)
{
    LogConfig config;
    config.minimumLevel = static_cast<LogLevel>(999);
    config.maxFileSizeBytes = 1;
    config.maxArchivedFiles = 1000;
    config.logFileName = "../escape.log";

    const auto sanitized = config.sanitized();

    EXPECT_EQ(sanitized.minimumLevel, LogLevel::Info);
    EXPECT_EQ(sanitized.maxFileSizeBytes, kDefaultMaxLogFileSizeBytes);
    EXPECT_EQ(sanitized.maxArchivedFiles, kMaxArchivedLogFilesLimit);
    EXPECT_EQ(sanitized.logFileName, "escape.log");

    LogConfig emptyName;
    emptyName.logFileName.clear();
    EXPECT_EQ(emptyName.sanitized().logFileName, "keymist.log");

    LogConfig dotName;
    dotName.logFileName = ".";
    EXPECT_EQ(dotName.sanitized().logFileName, "keymist.log");

    LogConfig valid;
    valid.maxFileSizeBytes = kDefaultMaxLogFileSizeBytes;
    valid.maxArchivedFiles = kDefaultMaxArchivedLogFiles;
    EXPECT_EQ(valid.sanitized().maxFileSizeBytes, kDefaultMaxLogFileSizeBytes);
    EXPECT_EQ(valid.sanitized().maxArchivedFiles, kDefaultMaxArchivedLogFiles);
}

TEST_F(LoggingTests, FiltersMessagesBelowMinimumLevel)
{
    auto configuration = config();
    configuration.minimumLevel = LogLevel::Warn;
    ASSERT_TRUE(Logger::instance().initialize(configuration));

    KEYMIST_LOG_TRACE("trace-message");
    KEYMIST_LOG_DEBUG("debug-message");
    KEYMIST_LOG_INFO("info-message");
    KEYMIST_LOG_WARN("warn-message");
    KEYMIST_LOG_ERROR("error-message");
    KEYMIST_LOG_CRITICAL("critical-message");

    Logger::instance().shutdown();

    const auto text = readFile(directory_ / "keymist.log");

    EXPECT_FALSE(contains(text, "trace-message"));
    EXPECT_FALSE(contains(text, "debug-message"));
    EXPECT_FALSE(contains(text, "info-message"));
    EXPECT_TRUE(contains(text, "warn-message"));
    EXPECT_TRUE(contains(text, "error-message"));
    EXPECT_TRUE(contains(text, "critical-message"));
    EXPECT_EQ(lineCount(text), std::size_t{3});
}

TEST_F(LoggingTests, WritesSeverityLabels)
{
    ASSERT_TRUE(Logger::instance().initialize(config()));

    KEYMIST_LOG_TRACE("trace-label");
    KEYMIST_LOG_DEBUG("debug-label");
    KEYMIST_LOG_INFO("info-label");
    KEYMIST_LOG_WARN("warn-label");
    KEYMIST_LOG_ERROR("error-label");
    KEYMIST_LOG_CRITICAL("critical-label");

    Logger::instance().shutdown();

    const auto text = readFile(directory_ / "keymist.log");

    EXPECT_TRUE(contains(text, "[TRACE]"));
    EXPECT_TRUE(contains(text, "[DEBUG]"));
    EXPECT_TRUE(contains(text, "[INFO]"));
    EXPECT_TRUE(contains(text, "[WARN]"));
    EXPECT_TRUE(contains(text, "[ERROR]"));
    EXPECT_TRUE(contains(text, "[CRITICAL]"));
}

TEST_F(LoggingTests, FormatsArgumentsAndEscapes)
{
    ASSERT_TRUE(Logger::instance().initialize(config()));

    const int value = 7;

    KEYMIST_LOG_INFO("int={} text={} bool={} float={} escaped={{}}", 42,
                     std::string_view("hello"), true, 3.5);
    KEYMIST_LOG_INFO("ptr={} null={}", &value, nullptr);
    KEYMIST_LOG_INFO("missing={} {}", 1);
    KEYMIST_LOG_INFO("extra", 1, 2);

    Logger::instance().shutdown();

    const auto text = readFile(directory_ / "keymist.log");

    EXPECT_TRUE(
        contains(text, "int=42 text=hello bool=true float=3.5 escaped={}"));
    EXPECT_TRUE(contains(text, "ptr=0x"));
    EXPECT_TRUE(contains(text, "null=nullptr"));
    EXPECT_TRUE(contains(text, "<missing argument>"));
    EXPECT_TRUE(contains(text, "[extra arguments: 1 2]"));
}

TEST_F(LoggingTests, WritesTimestampAtLineStart)
{
    ASSERT_TRUE(Logger::instance().initialize(config()));

    KEYMIST_LOG_INFO("timestamp-message");

    Logger::instance().shutdown();

    const auto text = readFile(directory_ / "keymist.log");
    EXPECT_TRUE(isTimestamp(text)) << text;
}

TEST_F(LoggingTests, RecordsCallerSourceLocation)
{
    ASSERT_TRUE(Logger::instance().initialize(config()));

    logFromHelper();

    Logger::instance().shutdown();

    const auto text = readFile(directory_ / "keymist.log");

    EXPECT_TRUE(contains(text, "source-location-message"));
    EXPECT_TRUE(contains(text, "logging_test.cpp"));
    EXPECT_TRUE(contains(text, "logFromHelper"));
}

TEST_F(LoggingTests, HandlesConcurrentWrites)
{
    auto configuration = config();
    configuration.maxFileSizeBytes = 16 * 1024 * 1024;
    ASSERT_TRUE(Logger::instance().initialize(configuration));

    constexpr int threadCount = 4;
    constexpr int messageCount = 50;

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

    const auto text = readFile(directory_ / "keymist.log");
    const auto expected = static_cast<std::size_t>(threadCount * messageCount);

    EXPECT_EQ(lineCount(text), expected);
    EXPECT_EQ(countOccurrences(text, "[INFO]"), expected);
    EXPECT_EQ(countOccurrences(text, "thread="), expected);

    std::size_t start = 0;
    while (start < text.size())
    {
        const auto end = text.find('\n', start);
        const auto line = text.substr(
            start, end == std::string::npos ? std::string::npos : end - start);

        EXPECT_TRUE(isTimestamp(line)) << line;
        EXPECT_EQ(countOccurrences(line, "[INFO]"), std::size_t{1}) << line;

        if (end == std::string::npos)
        {
            break;
        }

        start = end + 1;
    }
}

TEST_F(LoggingTests, CreatesNestedLogDirectory)
{
    auto configuration = config();
    configuration.logDirectory = directory_ / "nested" / "logs";

    ASSERT_TRUE(Logger::instance().initialize(configuration));

    KEYMIST_LOG_INFO("nested-message");

    Logger::instance().shutdown();

    const auto path = configuration.logDirectory / "keymist.log";
    EXPECT_TRUE(std::filesystem::exists(path));
    EXPECT_TRUE(contains(readFile(path), "nested-message"));
}

TEST_F(LoggingTests, RotatesAndBoundsArchivedFiles)
{
    auto configuration = config();
    configuration.maxFileSizeBytes = 512;
    configuration.maxArchivedFiles = 2;

    ASSERT_TRUE(Logger::instance().initialize(configuration));

    for (int index = 0; index < 100; ++index)
    {
        KEYMIST_LOG_INFO("rotation-line-{} padding padding padding padding",
                         index);
    }

    Logger::instance().shutdown();

    const auto base = directory_ / "keymist.log";
    const auto first = directory_ / "keymist.log.1";
    const auto second = directory_ / "keymist.log.2";
    const auto third = directory_ / "keymist.log.3";

    EXPECT_TRUE(std::filesystem::exists(base));
    EXPECT_TRUE(std::filesystem::exists(first));
    EXPECT_TRUE(std::filesystem::exists(second));
    EXPECT_FALSE(std::filesystem::exists(third));

    const auto sizeOf = [](const std::filesystem::path &path) {
        std::error_code error;
        const auto size = std::filesystem::file_size(path, error);
        return error ? std::uintmax_t{0} : size;
    };

    EXPECT_GT(sizeOf(base), 0u);
    EXPECT_LE(sizeOf(base), 512u);
    EXPECT_GT(sizeOf(first), 0u);
    EXPECT_LE(sizeOf(first), 512u);
    EXPECT_GT(sizeOf(second), 0u);
    EXPECT_LE(sizeOf(second), 512u);

    EXPECT_TRUE(contains(readFile(base), "rotation-line-99 "));
    EXPECT_TRUE(contains(readFile(first), "rotation-line-"));
}

TEST_F(LoggingTests, FallsBackWhenLogDirectoryIsAFile)
{
    const auto blocker = directory_ / "blocker";
    std::ofstream(blocker) << "not a directory";

    auto configuration = config();
    configuration.logDirectory = blocker;
    configuration.consoleEnabled = true;
    configuration.colorsEnabled = false;

    ConsoleCapture capture;

    EXPECT_FALSE(Logger::instance().initialize(configuration));
    EXPECT_FALSE(Logger::instance().isFileEnabled());

    KEYMIST_LOG_ERROR("fallback-message");
    Logger::instance().shutdown();

    EXPECT_TRUE(contains(capture.err(), "fallback-message")) << capture.err();
}

TEST_F(LoggingTests, AppliesMinimumLevelChanges)
{
    auto configuration = config();
    configuration.minimumLevel = LogLevel::Info;
    ASSERT_TRUE(Logger::instance().initialize(configuration));

    KEYMIST_LOG_DEBUG("before-change");
    Logger::instance().setMinimumLevel(LogLevel::Debug);
    EXPECT_EQ(Logger::instance().minimumLevel(), LogLevel::Debug);
    KEYMIST_LOG_DEBUG("after-change");

    Logger::instance().shutdown();

    const auto text = readFile(directory_ / "keymist.log");

    EXPECT_FALSE(contains(text, "before-change"));
    EXPECT_TRUE(contains(text, "after-change"));
}

TEST_F(LoggingTests, WritesInfoToStdoutAndErrorToStderr)
{
    auto configuration = config();
    configuration.consoleEnabled = true;
    configuration.fileEnabled = false;
    configuration.colorsEnabled = false;

    ConsoleCapture capture;

    ASSERT_TRUE(Logger::instance().initialize(configuration));

    KEYMIST_LOG_INFO("console-info");
    KEYMIST_LOG_ERROR("console-error");

    Logger::instance().shutdown();

    const auto out = capture.out();
    const auto err = capture.err();

    EXPECT_TRUE(contains(out, "[INFO]"));
    EXPECT_TRUE(contains(out, "console-info"));
    EXPECT_TRUE(isTimestamp(out)) << out;

    EXPECT_TRUE(contains(err, "[ERROR]"));
    EXPECT_TRUE(contains(err, "console-error"));
    EXPECT_TRUE(isTimestamp(err)) << err;
}

TEST_F(LoggingTests, WritesNoFileWhenFileOutputIsDisabled)
{
    auto configuration = config();
    configuration.consoleEnabled = false;
    configuration.fileEnabled = false;

    ASSERT_TRUE(Logger::instance().initialize(configuration));

    KEYMIST_LOG_INFO("dropped-message");

    Logger::instance().shutdown();

    EXPECT_FALSE(std::filesystem::exists(directory_ / "keymist.log"));
}

TEST_F(LoggingTests, KeepsLogFileNameInsideDirectory)
{
    auto configuration = config();
    const auto escapedName =
        directory_.path().filename().string() + "-escape.log";
    configuration.logFileName =
        (std::filesystem::path("..") / escapedName).string();

    ASSERT_TRUE(Logger::instance().initialize(configuration));

    KEYMIST_LOG_INFO("sanitized-message");

    Logger::instance().shutdown();

    EXPECT_TRUE(std::filesystem::exists(directory_ / escapedName));
    EXPECT_FALSE(std::filesystem::exists(directory_.path().parent_path() /
                                         escapedName));
}

} // namespace
