#include "keymist/core/errors/ErrorHandler.h"
#include "keymist/core/errors/Result.h"
#include "keymist/core/logging/Logger.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{

using keymist::core::errors::BadResultAccess;
using keymist::core::errors::Error;
using keymist::core::errors::ErrorCategory;
using keymist::core::errors::ErrorCode;
using keymist::core::errors::ErrorSeverity;
using keymist::core::errors::Result;
using keymist::core::errors::fromException;
using keymist::core::errors::makeError;
using keymist::core::errors::report;
using keymist::core::errors::reportCurrentException;
using keymist::core::logging::LogConfig;
using keymist::core::logging::Logger;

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
                ("keymist-error-test-" + std::string(name) + "-" + unique);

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

LogConfig baseConfig(const std::filesystem::path &directory)
{
    LogConfig config;
    config.minimumLevel = keymist::core::logging::LogLevel::Trace;
    config.consoleEnabled = false;
    config.fileEnabled = true;
    config.colorsEnabled = false;
    config.maxFileSizeBytes = 16 * 1024 * 1024;
    config.maxArchivedFiles = 1;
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

void testErrorConstruction()
{
    const auto error = makeError(ErrorCode::FileNotFound,
                                 ErrorCategory::FileSystem, "file missing");

    CHECK(error.code() == ErrorCode::FileNotFound);
    CHECK(error.category() == ErrorCategory::FileSystem);
    CHECK(error.severity() == ErrorSeverity::Recoverable);
    CHECK(std::string(error.message()) == "file missing");
    CHECK(!error.hasDetail());
    CHECK(!error.hasModule());
    CHECK(!error.hasContext());
    CHECK(error.isRecoverable());
    CHECK(!error.isCancelled());
    CHECK(!error.isInternal());
    CHECK(error.location().line() > 0);
    CHECK(contains(error.location().file_name(), "error_test.cpp"));
}

void testErrorDefaults()
{
    const auto project = makeError(ErrorCode::InvalidProject, "bad project");
    CHECK(project.category() == ErrorCategory::Project);
    CHECK(project.severity() == ErrorSeverity::Recoverable);

    const auto cancelled =
        makeError(ErrorCode::OperationCancelled, "cancelled");
    CHECK(cancelled.category() == ErrorCategory::General);
    CHECK(cancelled.severity() == ErrorSeverity::Cancelled);
    CHECK(cancelled.isCancelled());

    const auto internal = makeError(ErrorCode::InternalFailure, "broken");
    CHECK(internal.category() == ErrorCategory::Internal);
    CHECK(internal.severity() == ErrorSeverity::Internal);
    CHECK(internal.isInternal());

    const auto unknown = makeError(ErrorCode::GeneralUnknown, "unknown");
    CHECK(unknown.category() == ErrorCategory::General);
    CHECK(unknown.severity() == ErrorSeverity::Unrecoverable);

    const auto media =
        makeError(ErrorCode::UnsupportedMediaFormat, "format");
    CHECK(media.category() == ErrorCategory::Media);

    const auto file = makeError(ErrorCode::FileAccessDenied, "denied");
    CHECK(file.category() == ErrorCategory::FileSystem);

    // Explicit values override the defaults.
    const auto overridden =
        makeError(ErrorCode::InvalidArgument, ErrorCategory::Core,
                  ErrorSeverity::Unrecoverable, "bad argument");
    CHECK(overridden.category() == ErrorCategory::Core);
    CHECK(overridden.severity() == ErrorSeverity::Unrecoverable);

    CHECK(keymist::core::errors::isKnownErrorCode(ErrorCode::FileNotFound));
    CHECK(!keymist::core::errors::isKnownErrorCode(
        static_cast<ErrorCode>(9999)));
    CHECK(keymist::core::errors::isKnownErrorCategory(ErrorCategory::Media));
    CHECK(!keymist::core::errors::isKnownErrorCategory(
        static_cast<ErrorCategory>(9999)));
}

void testOptionalContext()
{
    const auto base = makeError(ErrorCode::FileAccessDenied, "denied");
    const auto detailed = base.withDetail("the OS returned access denied");
    const auto modular = detailed.withModule("media");
    const auto contextual = modular.withContext("loading clip");
    const auto twice = contextual.withContext("while importing");

    CHECK(!base.hasDetail());
    CHECK(detailed.hasDetail());
    CHECK(std::string(detailed.detail()) == "the OS returned access denied");
    CHECK(!detailed.hasModule());

    CHECK(modular.hasModule());
    CHECK(std::string(modular.module()) == "media");

    CHECK(contextual.hasContext());
    CHECK(std::string(contextual.context()) == "loading clip");
    CHECK(std::string(twice.context()) == "loading clip; while importing");

    // The original error is unchanged.
    CHECK(!base.hasContext());

    // The first producer owns the module; later layers cannot overwrite it.
    CHECK(std::string(contextual.module()) == "media");
    CHECK(std::string(contextual.withModule("project").module()) == "media");

    // Empty annotations are ignored.
    CHECK(!base.withDetail("").hasDetail());
    CHECK(!base.withContext("").hasContext());
    CHECK(!base.withModule("").hasModule());
}

void testSourceLocation()
{
    const auto error = makeError(ErrorCode::InvalidArgument, "bad");

    CHECK(error.location().line() > 0);
    CHECK(contains(error.location().file_name(), "error_test.cpp"));
    CHECK(contains(error.location().function_name(), "testSourceLocation"));
    CHECK(contains(error.format(), "error_test.cpp"));
    CHECK(contains(error.format(), "testSourceLocation"));
}

void testFormatting()
{
    const auto error =
        makeError(ErrorCode::InvalidProject, ErrorCategory::Project,
                  "bad project")
            .withDetail("missing timeline")
            .withModule("project")
            .withContext("while opening");

    const auto text = error.format();

    CHECK(contains(text, "[Project/InvalidProject]"));
    CHECK(contains(text, "bad project"));
    CHECK(contains(text, "detail: missing timeline"));
    CHECK(contains(text, "module: project"));
    CHECK(contains(text, "context: while opening"));
    CHECK(contains(text, "error_test.cpp"));
}

void testResultSuccess()
{
    Result<int> result = 42;
    CHECK(result.hasValue());
    CHECK(!result.hasError());
    CHECK(static_cast<bool>(result));
    CHECK_EQ(result.value(), 42);
    CHECK_EQ(result.valueOr(0), 42);

    const Result<int> constant = 7;
    CHECK_EQ(constant.value(), 7);
}

void testResultFailure()
{
    Result<int> result = makeError(ErrorCode::FileNotFound, "missing");

    CHECK(!result);
    CHECK(result.hasError());
    CHECK(!result.hasValue());
    CHECK(result.error().code() == ErrorCode::FileNotFound);
    CHECK(std::string(result.error().message()) == "missing");
    CHECK_EQ(result.valueOr(99), 99);
}

void testResultVoid()
{
    Result<void> success;
    CHECK(success.hasValue());
    CHECK(static_cast<bool>(success));
    success.value();

    Result<void> failure = makeError(ErrorCode::InvalidArgument, "bad");
    CHECK(!failure);
    CHECK(failure.hasError());
    CHECK(failure.error().code() == ErrorCode::InvalidArgument);

    bool caught = false;

    try
    {
        failure.value();
    }
    catch (const BadResultAccess &)
    {
        caught = true;
    }

    CHECK(caught);

    const auto explicitSuccess = Result<void>::success();
    CHECK(explicitSuccess.hasValue());

    const auto explicitFailure =
        Result<void>::failure(makeError(ErrorCode::FileNotFound, "x"));
    CHECK(!explicitFailure);
}

void testMoveOnlyValue()
{
    Result<std::unique_ptr<int>> result = std::make_unique<int>(7);
    CHECK(result.hasValue());

    auto value = std::move(result).value();
    CHECK(value != nullptr);
    CHECK_EQ(*value, 7);

    Result<std::unique_ptr<int>> failure =
        makeError(ErrorCode::FileNotFound, "missing");
    CHECK(!failure);
    CHECK(failure.error().code() == ErrorCode::FileNotFound);
}

void testInvalidResultAccess()
{
    Result<int> failure = makeError(ErrorCode::InvalidArgument, "bad");
    bool caught = false;

    try
    {
        (void)failure.value();
    }
    catch (const BadResultAccess &)
    {
        caught = true;
    }

    CHECK(caught);

    Result<int> success = 1;
    caught = false;

    try
    {
        (void)success.error();
    }
    catch (const BadResultAccess &)
    {
        caught = true;
    }

    CHECK(caught);

    Result<void> voidSuccess;
    caught = false;

    try
    {
        (void)voidSuccess.error();
    }
    catch (const BadResultAccess &)
    {
        caught = true;
    }

    CHECK(caught);
}

Result<int> loadMedia()
{
    return makeError(ErrorCode::FileAccessDenied, ErrorCategory::FileSystem,
                     "access denied")
        .withModule("media")
        .withDetail("the operating system denied read access");
}

Result<int> loadProject()
{
    auto media = loadMedia();

    if (!media)
    {
        return Result<int>::failure(
            media.error().withContext("while loading project media"));
    }

    return media;
}

void testErrorPropagation()
{
    auto result = loadProject();

    CHECK(!result);
    CHECK(result.error().code() == ErrorCode::FileAccessDenied);
    CHECK(result.error().category() == ErrorCategory::FileSystem);
    CHECK(result.error().severity() == ErrorSeverity::Recoverable);
    CHECK(std::string(result.error().module()) == "media");
    CHECK(result.error().hasDetail());
    CHECK(std::string(result.error().context()) ==
          "while loading project media");

    // A second boundary adds context without losing the root cause.
    const auto twice = result.error().withContext("while opening the project");
    CHECK(std::string(twice.context()) ==
          "while loading project media; while opening the project");
    CHECK(twice.code() == ErrorCode::FileAccessDenied);
    CHECK(std::string(twice.module()) == "media");
}

void testLoggingIntegration()
{
    TempDir directory("logging");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    const auto error =
        makeError(ErrorCode::FileNotFound, ErrorCategory::FileSystem,
                  "missing-file")
            .withModule("media")
            .withDetail("detail-text")
            .withContext("context-text");

    // Construction and annotation must not log anything.
    CHECK(readFile(directory.path() / "keymist.log").empty());

    report(error);
    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");
    CHECK(contains(text, "[WARN]")); // Recoverable maps to Warn.
    CHECK(contains(text, "FileSystem/FileNotFound"));
    CHECK(contains(text, "missing-file"));
    CHECK(contains(text, "detail: detail-text"));
    CHECK(contains(text, "module: media"));
    CHECK(contains(text, "context: context-text"));
    CHECK(contains(text, "error_test.cpp"));
    CHECK_EQ(lineCount(text), std::size_t{1});
}

void testSeverityLogLevels()
{
    TempDir directory("severity");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    report(makeError(ErrorCode::OperationCancelled, "cancelled-message"));
    report(makeError(ErrorCode::InvalidArgument, "invalid-message"));
    report(makeError(ErrorCode::GeneralUnknown, "unknown-message"));
    report(makeError(ErrorCode::InternalFailure, "internal-message"));

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");
    CHECK(contains(text, "[INFO]"));
    CHECK(contains(text, "cancelled-message"));
    CHECK(contains(text, "[WARN]"));
    CHECK(contains(text, "invalid-message"));
    CHECK(contains(text, "[ERROR]"));
    CHECK(contains(text, "unknown-message"));
    CHECK(contains(text, "[CRITICAL]"));
    CHECK(contains(text, "internal-message"));
    CHECK_EQ(lineCount(text), std::size_t{4});
}

void testReportWithContext()
{
    TempDir directory("report-context");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    const auto error = makeError(ErrorCode::FileReadFailed, "read-failed");
    report(error, "while reading the log");

    Logger::instance().shutdown();

    // Reporting with context must not modify the original error.
    CHECK(!error.hasContext());

    const auto text = readFile(directory.path() / "keymist.log");
    CHECK(contains(text, "read-failed"));
    CHECK(contains(text, "context: while reading the log"));
    CHECK_EQ(lineCount(text), std::size_t{1});
}

void testExceptionConversion()
{
    const auto known =
        fromException(std::make_exception_ptr(std::runtime_error("boom")));
    CHECK(known.code() == ErrorCode::InternalFailure);
    CHECK(known.category() == ErrorCategory::Internal);
    CHECK(known.severity() == ErrorSeverity::Internal);
    CHECK(contains(known.message(), "boom"));

    const auto direct = fromException(std::runtime_error("direct-boom"));
    CHECK(contains(direct.message(), "direct-boom"));

    const auto unknown = fromException(std::make_exception_ptr(42));
    CHECK(unknown.code() == ErrorCode::InternalFailure);
    CHECK(contains(unknown.message(), "Unknown"));

    const auto none = fromException(std::exception_ptr{});
    CHECK(none.code() == ErrorCode::InternalFailure);
    CHECK(contains(none.message(), "Unknown"));
}

void testReportCurrentException()
{
    TempDir directory("current");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    Error captured = makeError(ErrorCode::GeneralUnknown, "placeholder");

    try
    {
        throw std::runtime_error("current-boom");
    }
    catch (...)
    {
        captured = reportCurrentException("during test");
    }

    Logger::instance().shutdown();

    CHECK(captured.code() == ErrorCode::InternalFailure);
    CHECK(contains(captured.message(), "current-boom"));
    CHECK(std::string(captured.context()) == "during test");

    const auto text = readFile(directory.path() / "keymist.log");
    CHECK(contains(text, "current-boom"));
    CHECK(contains(text, "context: during test"));
    CHECK_EQ(lineCount(text), std::size_t{1});
}

void testThreadedReporting()
{
    TempDir directory("threads");
    CHECK(Logger::instance().initialize(baseConfig(directory.path())));

    constexpr int threadCount = 4;
    constexpr int perThread = 25;

    std::vector<std::thread> threads;
    threads.reserve(threadCount);

    for (int thread = 0; thread < threadCount; ++thread)
    {
        threads.emplace_back([thread] {
            for (int item = 0; item < perThread; ++item)
            {
                report(makeError(ErrorCode::InvalidArgument,
                                 "thread=" + std::to_string(thread) +
                                     " item=" + std::to_string(item)));
            }
        });
    }

    for (auto &thread : threads)
    {
        thread.join();
    }

    Logger::instance().shutdown();

    const auto text = readFile(directory.path() / "keymist.log");
    const auto expected = static_cast<std::size_t>(threadCount * perThread);

    CHECK_EQ(lineCount(text), expected);
    CHECK_EQ(countOccurrences(text, "[WARN]"), expected);
    CHECK_EQ(countOccurrences(text, "thread="), expected);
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
    std::printf("Keymist error handling tests\n\n");

    runTest("error construction", testErrorConstruction);
    runTest("error defaults", testErrorDefaults);
    runTest("optional context", testOptionalContext);
    runTest("source location", testSourceLocation);
    runTest("formatting", testFormatting);
    runTest("result success", testResultSuccess);
    runTest("result failure", testResultFailure);
    runTest("result void", testResultVoid);
    runTest("move-only value", testMoveOnlyValue);
    runTest("invalid result access", testInvalidResultAccess);
    runTest("error propagation", testErrorPropagation);
    runTest("logging integration", testLoggingIntegration);
    runTest("severity log levels", testSeverityLogLevels);
    runTest("report with context", testReportWithContext);
    runTest("exception conversion", testExceptionConversion);
    runTest("report current exception", testReportCurrentException);
    runTest("threaded reporting", testThreadedReporting);

    if (g_failures == 0)
    {
        std::printf("\nAll error handling tests passed.\n");
        return 0;
    }

    std::printf("\n%d error handling test check(s) failed.\n", g_failures);
    return 1;
}
