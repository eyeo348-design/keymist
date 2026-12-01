#include "keymist/core/errors/ErrorHandler.h"
#include "keymist/core/errors/Result.h"
#include "keymist/core/logging/Logger.h"

#include "TestHelpers.h"
#include "TemporaryDirectory.h"

#include <gtest/gtest.h>

#include <exception>
#include <filesystem>
#include <memory>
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
using keymist::core::errors::logLevelFor;
using keymist::core::errors::makeError;
using keymist::core::errors::report;
using keymist::core::errors::reportCurrentException;
using keymist::core::logging::LogConfig;
using keymist::core::logging::LogLevel;
using keymist::core::logging::Logger;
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
    config.maxFileSizeBytes = 16 * 1024 * 1024;
    config.maxArchivedFiles = 1;
    config.logDirectory = directory;
    config.logFileName = "keymist.log";
    return config;
}

// Tests that inspect reporting need a real logger writing to a temporary file.
// The fixture keeps every test isolated and shuts the logger down on exit.
class ErrorReportingTests : public ::testing::Test
{
protected:
    void TearDown() override
    {
        Logger::instance().shutdown();
    }

    void initializeLogger()
    {
        ASSERT_TRUE(Logger::instance().initialize(makeConfig(directory_.path())));
    }

    TemporaryDirectory directory_{"keymist-error-test"};
};

TEST(ErrorTests, ConstructsErrorWithExplicitValues)
{
    const auto error = makeError(ErrorCode::FileNotFound,
                                 ErrorCategory::FileSystem, "file missing");

    EXPECT_EQ(error.code(), ErrorCode::FileNotFound);
    EXPECT_EQ(error.category(), ErrorCategory::FileSystem);
    EXPECT_EQ(error.severity(), ErrorSeverity::Recoverable);
    EXPECT_EQ(std::string(error.message()), "file missing");
    EXPECT_FALSE(error.hasDetail());
    EXPECT_FALSE(error.hasModule());
    EXPECT_FALSE(error.hasContext());
    EXPECT_TRUE(error.isRecoverable());
    EXPECT_FALSE(error.isCancelled());
    EXPECT_FALSE(error.isInternal());
    EXPECT_GT(error.location().line(), 0u);
    EXPECT_TRUE(contains(error.location().file_name(), "error_test.cpp"));
}

TEST(ErrorTests, DerivesCategoryAndSeverityFromCode)
{
    const auto project = makeError(ErrorCode::InvalidProject, "bad project");
    EXPECT_EQ(project.category(), ErrorCategory::Project);
    EXPECT_EQ(project.severity(), ErrorSeverity::Recoverable);

    const auto cancelled =
        makeError(ErrorCode::OperationCancelled, "cancelled");
    EXPECT_EQ(cancelled.category(), ErrorCategory::General);
    EXPECT_EQ(cancelled.severity(), ErrorSeverity::Cancelled);
    EXPECT_TRUE(cancelled.isCancelled());

    const auto internal = makeError(ErrorCode::InternalFailure, "broken");
    EXPECT_EQ(internal.category(), ErrorCategory::Internal);
    EXPECT_EQ(internal.severity(), ErrorSeverity::Internal);
    EXPECT_TRUE(internal.isInternal());

    const auto unknown = makeError(ErrorCode::GeneralUnknown, "unknown");
    EXPECT_EQ(unknown.category(), ErrorCategory::General);
    EXPECT_EQ(unknown.severity(), ErrorSeverity::Unrecoverable);

    const auto media = makeError(ErrorCode::UnsupportedMediaFormat, "format");
    EXPECT_EQ(media.category(), ErrorCategory::Media);

    const auto file = makeError(ErrorCode::FileAccessDenied, "denied");
    EXPECT_EQ(file.category(), ErrorCategory::FileSystem);

    // Explicit values override the code defaults.
    const auto overridden =
        makeError(ErrorCode::InvalidArgument, ErrorCategory::Core,
                  ErrorSeverity::Unrecoverable, "bad argument");
    EXPECT_EQ(overridden.category(), ErrorCategory::Core);
    EXPECT_EQ(overridden.severity(), ErrorSeverity::Unrecoverable);

    EXPECT_TRUE(keymist::core::errors::isKnownErrorCode(ErrorCode::FileNotFound));
    EXPECT_FALSE(keymist::core::errors::isKnownErrorCode(
        static_cast<ErrorCode>(9999)));
    EXPECT_TRUE(
        keymist::core::errors::isKnownErrorCategory(ErrorCategory::Media));
    EXPECT_FALSE(keymist::core::errors::isKnownErrorCategory(
        static_cast<ErrorCategory>(9999)));
}

TEST(ErrorTests, AppendsOptionalContext)
{
    const auto base = makeError(ErrorCode::FileAccessDenied, "denied");
    const auto detailed = base.withDetail("the OS returned access denied");
    const auto modular = detailed.withModule("media");
    const auto contextual = modular.withContext("loading clip");
    const auto twice = contextual.withContext("while importing");

    EXPECT_FALSE(base.hasDetail());
    EXPECT_TRUE(detailed.hasDetail());
    EXPECT_EQ(std::string(detailed.detail()), "the OS returned access denied");
    EXPECT_FALSE(detailed.hasModule());

    EXPECT_TRUE(modular.hasModule());
    EXPECT_EQ(std::string(modular.module()), "media");

    EXPECT_TRUE(contextual.hasContext());
    EXPECT_EQ(std::string(contextual.context()), "loading clip");
    EXPECT_EQ(std::string(twice.context()), "loading clip; while importing");

    // Annotating returns a copy; the original error is unchanged.
    EXPECT_FALSE(base.hasContext());

    // The first producer owns the module.
    EXPECT_EQ(std::string(contextual.module()), "media");
    EXPECT_EQ(std::string(contextual.withModule("project").module()), "media");

    // Empty annotations are ignored.
    EXPECT_FALSE(base.withDetail("").hasDetail());
    EXPECT_FALSE(base.withContext("").hasContext());
    EXPECT_FALSE(base.withModule("").hasModule());
}

TEST(ErrorTests, CapturesSourceLocation)
{
    const auto error = makeError(ErrorCode::InvalidArgument, "bad");

    EXPECT_GT(error.location().line(), 0u);
    EXPECT_TRUE(contains(error.location().file_name(), "error_test.cpp"));
    EXPECT_TRUE(contains(error.location().function_name(), "CapturesSourceLocation"));

    const auto text = error.format();
    EXPECT_TRUE(contains(text, "error_test.cpp"));
    EXPECT_TRUE(contains(text, "CapturesSourceLocation"));
}

TEST(ErrorTests, FormatsTechnicalDetails)
{
    const auto error =
        makeError(ErrorCode::InvalidProject, ErrorCategory::Project,
                  "bad project")
            .withDetail("missing timeline")
            .withModule("project")
            .withContext("while opening");

    const auto text = error.format();

    EXPECT_TRUE(contains(text, "[Project/InvalidProject]"));
    EXPECT_TRUE(contains(text, "bad project"));
    EXPECT_TRUE(contains(text, "detail: missing timeline"));
    EXPECT_TRUE(contains(text, "module: project"));
    EXPECT_TRUE(contains(text, "context: while opening"));
    EXPECT_TRUE(contains(text, "error_test.cpp"));
}

TEST(ResultTests, SuccessHoldsValue)
{
    Result<int> result = 42;
    EXPECT_TRUE(result.hasValue());
    EXPECT_FALSE(result.hasError());
    EXPECT_TRUE(static_cast<bool>(result));
    EXPECT_EQ(result.value(), 42);
    EXPECT_EQ(result.valueOr(0), 42);

    const Result<int> constant = 7;
    EXPECT_EQ(constant.value(), 7);
}

TEST(ResultTests, FailureHoldsError)
{
    Result<int> result = makeError(ErrorCode::FileNotFound, "missing");

    EXPECT_FALSE(result);
    EXPECT_TRUE(result.hasError());
    EXPECT_FALSE(result.hasValue());
    EXPECT_EQ(result.error().code(), ErrorCode::FileNotFound);
    EXPECT_EQ(std::string(result.error().message()), "missing");
    EXPECT_EQ(result.valueOr(99), 99);
}

TEST(ResultTests, VoidReportsSuccessAndFailure)
{
    Result<void> success;
    EXPECT_TRUE(success.hasValue());
    EXPECT_TRUE(static_cast<bool>(success));
    EXPECT_NO_THROW(success.value());

    Result<void> failure = makeError(ErrorCode::InvalidArgument, "bad");
    EXPECT_FALSE(failure);
    EXPECT_TRUE(failure.hasError());
    EXPECT_EQ(failure.error().code(), ErrorCode::InvalidArgument);
    EXPECT_THROW((void)failure.value(), BadResultAccess);

    const auto explicitSuccess = Result<void>::success();
    EXPECT_TRUE(explicitSuccess.hasValue());

    const auto explicitFailure =
        Result<void>::failure(makeError(ErrorCode::FileNotFound, "x"));
    EXPECT_FALSE(explicitFailure);
}

TEST(ResultTests, SupportsMoveOnlyValues)
{
    Result<std::unique_ptr<int>> result = std::make_unique<int>(7);
    EXPECT_TRUE(result.hasValue());

    auto value = std::move(result).value();
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(*value, 7);

    Result<std::unique_ptr<int>> failure =
        makeError(ErrorCode::FileNotFound, "missing");
    EXPECT_FALSE(failure);
    EXPECT_EQ(failure.error().code(), ErrorCode::FileNotFound);
}

TEST(ResultTests, ThrowsOnInvalidAccess)
{
    Result<int> failure = makeError(ErrorCode::InvalidArgument, "bad");
    EXPECT_THROW((void)failure.value(), BadResultAccess);

    Result<int> success = 1;
    EXPECT_THROW((void)success.error(), BadResultAccess);

    Result<void> voidSuccess;
    EXPECT_THROW((void)voidSuccess.error(), BadResultAccess);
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

TEST(ResultTests, PropagatesErrorContext)
{
    auto result = loadProject();

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::FileAccessDenied);
    EXPECT_EQ(result.error().category(), ErrorCategory::FileSystem);
    EXPECT_EQ(result.error().severity(), ErrorSeverity::Recoverable);
    EXPECT_EQ(std::string(result.error().module()), "media");
    EXPECT_TRUE(result.error().hasDetail());
    EXPECT_EQ(std::string(result.error().context()),
              "while loading project media");

    // A second boundary adds context without losing the root cause.
    const auto twice = result.error().withContext("while opening the project");
    EXPECT_EQ(std::string(twice.context()),
              "while loading project media; while opening the project");
    EXPECT_EQ(twice.code(), ErrorCode::FileAccessDenied);
    EXPECT_EQ(std::string(twice.module()), "media");
}

TEST(ErrorHandlerTests, MapsSeverityToLogLevel)
{
    EXPECT_EQ(logLevelFor(ErrorSeverity::Recoverable), LogLevel::Warn);
    EXPECT_EQ(logLevelFor(ErrorSeverity::Unrecoverable), LogLevel::Error);
    EXPECT_EQ(logLevelFor(ErrorSeverity::Cancelled), LogLevel::Info);
    EXPECT_EQ(logLevelFor(ErrorSeverity::Internal), LogLevel::Critical);
}

TEST_F(ErrorReportingTests, ReportsErrorOnceThroughLogger)
{
    initializeLogger();

    const auto error =
        makeError(ErrorCode::FileNotFound, ErrorCategory::FileSystem,
                  "missing-file")
            .withModule("media")
            .withDetail("detail-text")
            .withContext("context-text");

    // Construction and annotation must not log anything.
    EXPECT_TRUE(readFile(directory_ / "keymist.log").empty());

    report(error);
    Logger::instance().shutdown();

    const auto text = readFile(directory_ / "keymist.log");
    EXPECT_TRUE(contains(text, "[WARN]"));
    EXPECT_TRUE(contains(text, "FileSystem/FileNotFound"));
    EXPECT_TRUE(contains(text, "missing-file"));
    EXPECT_TRUE(contains(text, "detail: detail-text"));
    EXPECT_TRUE(contains(text, "module: media"));
    EXPECT_TRUE(contains(text, "context: context-text"));
    EXPECT_TRUE(contains(text, "error_test.cpp"));
    EXPECT_EQ(lineCount(text), std::size_t{1});
}

TEST_F(ErrorReportingTests, WritesOneLinePerReportedSeverity)
{
    initializeLogger();

    report(makeError(ErrorCode::OperationCancelled, "cancelled-message"));
    report(makeError(ErrorCode::InvalidArgument, "invalid-message"));
    report(makeError(ErrorCode::GeneralUnknown, "unknown-message"));
    report(makeError(ErrorCode::InternalFailure, "internal-message"));

    Logger::instance().shutdown();

    const auto text = readFile(directory_ / "keymist.log");
    EXPECT_TRUE(contains(text, "[INFO]"));
    EXPECT_TRUE(contains(text, "cancelled-message"));
    EXPECT_TRUE(contains(text, "[WARN]"));
    EXPECT_TRUE(contains(text, "invalid-message"));
    EXPECT_TRUE(contains(text, "[ERROR]"));
    EXPECT_TRUE(contains(text, "unknown-message"));
    EXPECT_TRUE(contains(text, "[CRITICAL]"));
    EXPECT_TRUE(contains(text, "internal-message"));
    EXPECT_EQ(lineCount(text), std::size_t{4});
}

TEST_F(ErrorReportingTests, ReportWithContextKeepsOriginalUnchanged)
{
    initializeLogger();

    const auto error = makeError(ErrorCode::FileReadFailed, "read-failed");
    report(error, "while reading the log");

    Logger::instance().shutdown();

    EXPECT_FALSE(error.hasContext());

    const auto text = readFile(directory_ / "keymist.log");
    EXPECT_TRUE(contains(text, "read-failed"));
    EXPECT_TRUE(contains(text, "context: while reading the log"));
    EXPECT_EQ(lineCount(text), std::size_t{1});
}

TEST(ErrorExceptionTests, ConvertsStandardAndUnknownExceptions)
{
    const auto known =
        fromException(std::make_exception_ptr(std::runtime_error("boom")));
    EXPECT_EQ(known.code(), ErrorCode::InternalFailure);
    EXPECT_EQ(known.category(), ErrorCategory::Internal);
    EXPECT_EQ(known.severity(), ErrorSeverity::Internal);
    EXPECT_TRUE(contains(known.message(), "boom"));

    const auto direct = fromException(std::runtime_error("direct-boom"));
    EXPECT_TRUE(contains(direct.message(), "direct-boom"));

    const auto unknown = fromException(std::make_exception_ptr(42));
    EXPECT_EQ(unknown.code(), ErrorCode::InternalFailure);
    EXPECT_TRUE(contains(unknown.message(), "Unknown"));

    const auto none = fromException(std::exception_ptr{});
    EXPECT_EQ(none.code(), ErrorCode::InternalFailure);
    EXPECT_TRUE(contains(none.message(), "Unknown"));
}

TEST_F(ErrorReportingTests, ReportsCurrentException)
{
    initializeLogger();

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

    EXPECT_EQ(captured.code(), ErrorCode::InternalFailure);
    EXPECT_TRUE(contains(captured.message(), "current-boom"));
    EXPECT_EQ(std::string(captured.context()), "during test");

    const auto text = readFile(directory_ / "keymist.log");
    EXPECT_TRUE(contains(text, "current-boom"));
    EXPECT_TRUE(contains(text, "context: during test"));
    EXPECT_EQ(lineCount(text), std::size_t{1});
}

TEST_F(ErrorReportingTests, HandlesThreadedReporting)
{
    initializeLogger();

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

    const auto text = readFile(directory_ / "keymist.log");
    const auto expected = static_cast<std::size_t>(threadCount * perThread);

    EXPECT_EQ(lineCount(text), expected);
    EXPECT_EQ(countOccurrences(text, "[WARN]"), expected);
    EXPECT_EQ(countOccurrences(text, "thread="), expected);
}

} // namespace
