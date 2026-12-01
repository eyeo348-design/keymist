#include "application/ApplicationExitCode.h"
#include "application/ApplicationLifecycle.h"
#include "application/ApplicationMetadata.h"
#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/Result.h"
#include "keymist/core/logging/LogConfig.h"
#include "keymist/core/logging/Logger.h"

#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{

using keymist::ApplicationExitCode;
using keymist::ApplicationLifecycle;
using keymist::ApplicationMetadata;
using keymist::ApplicationState;
using keymist::applicationMetadata;
using keymist::canTransition;
using keymist::core::errors::Error;
using keymist::core::errors::ErrorCategory;
using keymist::core::errors::ErrorCode;
using keymist::core::errors::ErrorSeverity;
using keymist::core::errors::Result;
using keymist::core::errors::makeError;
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

// Keeps the expected cleanup-failure reports from polluting test output. The
// logger is still initialized, so report() exercises the real integration path.
class LogSilencer
{
public:
    LogSilencer()
    {
        LogConfig config;
        config.consoleEnabled = false;
        config.fileEnabled = false;
        config.colorsEnabled = false;
        (void)Logger::instance().initialize(config);
    }

    ~LogSilencer()
    {
        Logger::instance().shutdown();
    }

    LogSilencer(const LogSilencer &) = delete;
    LogSilencer &operator=(const LogSilencer &) = delete;
};

Result<void> succeed()
{
    return Result<void>::success();
}

void testInitialState()
{
    ApplicationLifecycle lifecycle;

    CHECK(lifecycle.state() == ApplicationState::Uninitialized);
    CHECK(!lifecycle.isInitializing());
    CHECK(!lifecycle.isReady());
    CHECK(!lifecycle.isRunning());
    CHECK(!lifecycle.isShuttingDown());
    CHECK(!lifecycle.isStopped());
    CHECK(!lifecycle.hasFailed());
    CHECK(!lifecycle.hasFailure());
    CHECK(lifecycle.failure() == nullptr);
    CHECK_EQ(lifecycle.initializedStepCount(), std::size_t{0});
}

void testTransitionRules()
{
    CHECK(canTransition(ApplicationState::Uninitialized,
                        ApplicationState::Initializing));
    CHECK(!canTransition(ApplicationState::Uninitialized,
                         ApplicationState::Ready));

    CHECK(canTransition(ApplicationState::Initializing,
                        ApplicationState::Ready));
    CHECK(canTransition(ApplicationState::Initializing,
                        ApplicationState::Failed));
    CHECK(!canTransition(ApplicationState::Initializing,
                         ApplicationState::Running));

    CHECK(canTransition(ApplicationState::Ready, ApplicationState::Running));
    CHECK(canTransition(ApplicationState::Ready,
                        ApplicationState::ShuttingDown));
    CHECK(canTransition(ApplicationState::Ready, ApplicationState::Failed));

    CHECK(canTransition(ApplicationState::Running,
                        ApplicationState::ShuttingDown));
    CHECK(canTransition(ApplicationState::Running, ApplicationState::Failed));

    CHECK(canTransition(ApplicationState::ShuttingDown,
                        ApplicationState::Stopped));
    CHECK(canTransition(ApplicationState::Failed, ApplicationState::Stopped));
    CHECK(!canTransition(ApplicationState::Stopped,
                         ApplicationState::Initializing));
}

void testValidTransitions()
{
    ApplicationLifecycle lifecycle;

    CHECK(lifecycle.beginInitialization());
    CHECK(lifecycle.state() == ApplicationState::Initializing);
    CHECK(lifecycle.isInitializing());

    CHECK(lifecycle.initialize("first", succeed));
    CHECK_EQ(lifecycle.initializedStepCount(), std::size_t{1});

    CHECK(lifecycle.markReady());
    CHECK(lifecycle.state() == ApplicationState::Ready);
    CHECK(lifecycle.isReady());

    CHECK(lifecycle.markRunning());
    CHECK(lifecycle.state() == ApplicationState::Running);
    CHECK(lifecycle.isRunning());

    CHECK(lifecycle.requestShutdown());
    CHECK(lifecycle.state() == ApplicationState::ShuttingDown);
    CHECK(lifecycle.isShuttingDown());

    CHECK(lifecycle.completeShutdown());
    CHECK(lifecycle.state() == ApplicationState::Stopped);
    CHECK(lifecycle.isStopped());
    CHECK_EQ(lifecycle.initializedStepCount(), std::size_t{0});
}

void testInvalidTransitions()
{
    {
        ApplicationLifecycle lifecycle;

        const auto ready = lifecycle.markReady();
        CHECK(!ready);
        CHECK(ready.error().code() == ErrorCode::InternalFailure);
        CHECK(lifecycle.state() == ApplicationState::Uninitialized);
    }

    {
        ApplicationLifecycle lifecycle;

        CHECK(lifecycle.beginInitialization());

        const auto secondBegin = lifecycle.beginInitialization();
        CHECK(!secondBegin);
        CHECK(lifecycle.state() == ApplicationState::Initializing);

        const auto running = lifecycle.markRunning();
        CHECK(!running);
        CHECK(lifecycle.state() == ApplicationState::Initializing);

        CHECK(!lifecycle.requestShutdown());
        CHECK(lifecycle.state() == ApplicationState::Initializing);

        CHECK(lifecycle.markReady());

        const auto secondReady = lifecycle.markReady();
        CHECK(!secondReady);
        CHECK(lifecycle.state() == ApplicationState::Ready);

        CHECK(lifecycle.markRunning());

        const auto secondRunning = lifecycle.markRunning();
        CHECK(!secondRunning);
        CHECK(lifecycle.state() == ApplicationState::Running);

        CHECK(lifecycle.requestShutdown());
        CHECK(!lifecycle.requestShutdown());
        CHECK(lifecycle.state() == ApplicationState::ShuttingDown);

        const auto lateRunning = lifecycle.markRunning();
        CHECK(!lateRunning);

        CHECK(lifecycle.completeShutdown());

        const auto restart = lifecycle.beginInitialization();
        CHECK(!restart);
        CHECK(lifecycle.state() == ApplicationState::Stopped);
    }
}

void testSuccessfulStartupOrder()
{
    std::vector<std::string> startupOrder;
    std::vector<std::string> cleanupOrder;

    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());

    for (const char *name : {"one", "two", "three"})
    {
        const std::string stepName = name;

        const auto result = lifecycle.initialize(
            stepName,
            [&startupOrder, stepName]() {
                startupOrder.push_back(stepName);
                return Result<void>::success();
            },
            [&cleanupOrder, stepName]() {
                cleanupOrder.push_back(stepName);
            });

        CHECK(result);
    }

    CHECK_EQ(lifecycle.initializedStepCount(), std::size_t{3});

    CHECK(lifecycle.markReady());
    CHECK(lifecycle.markRunning());
    CHECK(lifecycle.requestShutdown());
    CHECK(lifecycle.completeShutdown());

    CHECK((startupOrder ==
           std::vector<std::string>{"one", "two", "three"}));
    CHECK((cleanupOrder ==
           std::vector<std::string>{"three", "two", "one"}));
}

void testFailedInitialization()
{
    std::vector<std::string> cleanupOrder;

    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());

    CHECK(lifecycle.initialize("first", succeed, [&cleanupOrder]() {
        cleanupOrder.push_back("first");
    }));

    const auto failure = lifecycle.initialize(
        "second",
        []() {
            return Result<void>::failure(
                makeError(ErrorCode::FileNotFound, "missing")
                    .withModule("test")
                    .withDetail("detail"));
        },
        [&cleanupOrder]() { cleanupOrder.push_back("second"); });

    CHECK(!failure);
    CHECK(failure.error().code() == ErrorCode::FileNotFound);
    CHECK(lifecycle.state() == ApplicationState::Failed);
    CHECK(lifecycle.hasFailed());
    CHECK(lifecycle.hasFailure());

    const Error *stored = lifecycle.failure();
    CHECK(stored != nullptr);

    if (stored != nullptr)
    {
        CHECK(stored->code() == ErrorCode::FileNotFound);
        CHECK(stored->category() == ErrorCategory::FileSystem);
        CHECK(stored->severity() == ErrorSeverity::Recoverable);
        CHECK_EQ(stored->module(), std::string_view("test"));
        CHECK_EQ(stored->detail(), std::string_view("detail"));
        CHECK(stored->context().find("second") != std::string_view::npos);
    }

    // Only the successful step is recorded for cleanup.
    CHECK_EQ(lifecycle.initializedStepCount(), std::size_t{1});

    CHECK(lifecycle.completeShutdown());
    CHECK(cleanupOrder == std::vector<std::string>{"first"});
    CHECK(lifecycle.state() == ApplicationState::Stopped);
}

void testReverseOrderCleanup()
{
    std::vector<int> cleanupOrder;

    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());

    for (int index = 1; index <= 4; ++index)
    {
        const auto result = lifecycle.initialize(
            "step-" + std::to_string(index), succeed,
            [&cleanupOrder, index]() { cleanupOrder.push_back(index); });

        CHECK(result);
    }

    CHECK(lifecycle.markReady());
    CHECK(lifecycle.requestShutdown());
    CHECK(lifecycle.completeShutdown());

    CHECK((cleanupOrder == std::vector<int>{4, 3, 2, 1}));
}

void testShutdownIdempotency()
{
    int cleanupCount = 0;

    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());
    CHECK(lifecycle.initialize("one", succeed, [&cleanupCount]() {
        ++cleanupCount;
    }));
    CHECK(lifecycle.markReady());
    CHECK(lifecycle.markRunning());

    CHECK(lifecycle.requestShutdown());
    CHECK(!lifecycle.requestShutdown());
    CHECK(lifecycle.state() == ApplicationState::ShuttingDown);

    CHECK(lifecycle.completeShutdown());
    CHECK_EQ(cleanupCount, 1);

    CHECK(lifecycle.completeShutdown());
    CHECK_EQ(cleanupCount, 1);
    CHECK(lifecycle.state() == ApplicationState::Stopped);
}

void testShutdownAfterFailure()
{
    int cleanupCount = 0;

    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());
    CHECK(lifecycle.initialize("one", succeed, [&cleanupCount]() {
        ++cleanupCount;
    }));

    const auto failed = lifecycle.initialize(
        "two", []() {
            return Result<void>::failure(
                makeError(ErrorCode::InternalFailure, "boom"));
        });

    CHECK(!failed);
    CHECK(lifecycle.hasFailed());

    CHECK(lifecycle.completeShutdown());
    CHECK_EQ(cleanupCount, 1);
    CHECK(lifecycle.state() == ApplicationState::Stopped);

    CHECK(lifecycle.completeShutdown());
    CHECK_EQ(cleanupCount, 1);
}

void testErrorPropagation()
{
    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());

    const auto result = lifecycle.initialize("media loading", []() {
        return Result<void>::failure(
            makeError(ErrorCode::FileAccessDenied, "Cannot read media")
                .withModule("media")
                .withDetail("access denied")
                .withContext("while opening clip 3"));
    });

    CHECK(!result);

    const Error &returned = result.error();
    CHECK(returned.code() == ErrorCode::FileAccessDenied);
    CHECK(returned.category() == ErrorCategory::FileSystem);
    CHECK_EQ(returned.module(), std::string_view("media"));
    CHECK_EQ(returned.detail(), std::string_view("access denied"));
    CHECK(returned.context().find("while opening clip 3") !=
          std::string_view::npos);
    CHECK(returned.context().find("media loading") != std::string_view::npos);

    const Error *stored = lifecycle.failure();
    CHECK(stored != nullptr);

    if (stored != nullptr)
    {
        CHECK(stored->code() == returned.code());
        CHECK(stored->category() == returned.category());
        CHECK_EQ(stored->context(), returned.context());
    }
}

void testExceptionConversion()
{
    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());

    const auto result = lifecycle.initialize("throwing", []() -> Result<void> {
        throw std::runtime_error("startup exploded");
    });

    CHECK(!result);
    CHECK(result.error().code() == ErrorCode::InternalFailure);
    CHECK(result.error().category() == ErrorCategory::Internal);
    CHECK(result.error().severity() == ErrorSeverity::Internal);
    CHECK(result.error().message().find("startup exploded") !=
          std::string_view::npos);
    CHECK(lifecycle.state() == ApplicationState::Failed);

    CHECK(lifecycle.completeShutdown());
}

void testCleanupFailure()
{
    int completedCleanups = 0;

    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());
    CHECK(lifecycle.initialize("one", succeed, [&completedCleanups]() {
        ++completedCleanups;
    }));
    CHECK(lifecycle.initialize("two", succeed, []() {
        throw std::runtime_error("cleanup exploded");
    }));

    CHECK(lifecycle.markReady());
    CHECK(lifecycle.requestShutdown());

    // Reverse order runs "two" first; it throws, but "one" must still run.
    CHECK(!lifecycle.completeShutdown());
    CHECK_EQ(completedCleanups, 1);
    CHECK(lifecycle.state() == ApplicationState::Stopped);

    CHECK(lifecycle.completeShutdown());
    CHECK_EQ(completedCleanups, 1);
}

void testFailureAfterReady()
{
    ApplicationLifecycle lifecycle;
    CHECK(lifecycle.beginInitialization());
    CHECK(lifecycle.markReady());
    CHECK(lifecycle.state() == ApplicationState::Ready);

    lifecycle.recordFailure(
        makeError(ErrorCode::InvalidProject, "invalid project"));

    CHECK(lifecycle.state() == ApplicationState::Failed);
    CHECK(lifecycle.hasFailure());
    CHECK(lifecycle.failure() != nullptr);

    if (lifecycle.failure() != nullptr)
    {
        CHECK(lifecycle.failure()->code() == ErrorCode::InvalidProject);
    }

    CHECK(lifecycle.completeShutdown());
    CHECK(lifecycle.state() == ApplicationState::Stopped);
}

void testEmergencyShutdown()
{
    ApplicationLifecycle lifecycle;

    CHECK(lifecycle.completeShutdown());
    CHECK(lifecycle.state() == ApplicationState::Stopped);
    CHECK(lifecycle.completeShutdown());
}

void testMetadata()
{
    const ApplicationMetadata metadata = applicationMetadata();

    CHECK_EQ(metadata.name, std::string_view("Keymist"));
    CHECK(!metadata.version.empty());
    CHECK(!metadata.buildType.empty());
    CHECK(metadata.organization.empty());
}

void testExitCodes()
{
    CHECK_EQ(static_cast<int>(ApplicationExitCode::Success), 0);
    CHECK_EQ(static_cast<int>(ApplicationExitCode::StartupFailure), 1);
    CHECK_EQ(static_cast<int>(ApplicationExitCode::UnexpectedFailure), 2);
    CHECK_EQ(static_cast<int>(ApplicationExitCode::ShutdownFailure), 3);
    CHECK_EQ(keymist::toString(ApplicationExitCode::Success),
             std::string_view("Success"));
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
    std::printf("Keymist application lifecycle tests\n\n");

    LogSilencer silencer;

    runTest("initial state", testInitialState);
    runTest("transition rules", testTransitionRules);
    runTest("valid transitions", testValidTransitions);
    runTest("invalid transitions", testInvalidTransitions);
    runTest("successful startup order", testSuccessfulStartupOrder);
    runTest("failed initialization", testFailedInitialization);
    runTest("reverse-order cleanup", testReverseOrderCleanup);
    runTest("shutdown idempotency", testShutdownIdempotency);
    runTest("shutdown after failure", testShutdownAfterFailure);
    runTest("error propagation", testErrorPropagation);
    runTest("exception conversion", testExceptionConversion);
    runTest("cleanup failure", testCleanupFailure);
    runTest("failure after ready", testFailureAfterReady);
    runTest("emergency shutdown", testEmergencyShutdown);
    runTest("metadata", testMetadata);
    runTest("exit codes", testExitCodes);

    if (g_failures == 0)
    {
        std::printf("\nAll application lifecycle tests passed.\n");
        return 0;
    }

    std::printf("\n%d application lifecycle test check(s) failed.\n",
                g_failures);
    return 1;
}
