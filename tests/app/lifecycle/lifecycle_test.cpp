#include "application/ApplicationExitCode.h"
#include "application/ApplicationLifecycle.h"
#include "application/ApplicationMetadata.h"

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/Result.h"
#include "keymist/core/logging/LogConfig.h"
#include "keymist/core/logging/Logger.h"

#include <gtest/gtest.h>

#include <cstddef>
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

Result<void> succeed()
{
    return Result<void>::success();
}

// The lifecycle does not log, but cleanup failures are reported through the
// central logger. The fixture silences that output without bypassing the real
// reporting path.
class LifecycleTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        LogConfig config;
        config.consoleEnabled = false;
        config.fileEnabled = false;
        config.colorsEnabled = false;
        (void)Logger::instance().initialize(config);
    }

    void TearDown() override
    {
        Logger::instance().shutdown();
    }
};

TEST_F(LifecycleTests, InitialStateIsUninitialized)
{
    ApplicationLifecycle lifecycle;

    EXPECT_EQ(lifecycle.state(), ApplicationState::Uninitialized);
    EXPECT_FALSE(lifecycle.isInitializing());
    EXPECT_FALSE(lifecycle.isReady());
    EXPECT_FALSE(lifecycle.isRunning());
    EXPECT_FALSE(lifecycle.isShuttingDown());
    EXPECT_FALSE(lifecycle.isStopped());
    EXPECT_FALSE(lifecycle.hasFailed());
    EXPECT_FALSE(lifecycle.hasFailure());
    EXPECT_EQ(lifecycle.failure(), nullptr);
    EXPECT_EQ(lifecycle.initializedStepCount(), std::size_t{0});
}

TEST_F(LifecycleTests, DeclaresValidTransitions)
{
    EXPECT_TRUE(
        canTransition(ApplicationState::Uninitialized,
                      ApplicationState::Initializing));
    EXPECT_FALSE(
        canTransition(ApplicationState::Uninitialized, ApplicationState::Ready));

    EXPECT_TRUE(
        canTransition(ApplicationState::Initializing, ApplicationState::Ready));
    EXPECT_TRUE(
        canTransition(ApplicationState::Initializing, ApplicationState::Failed));
    EXPECT_FALSE(
        canTransition(ApplicationState::Initializing, ApplicationState::Running));

    EXPECT_TRUE(
        canTransition(ApplicationState::Ready, ApplicationState::Running));
    EXPECT_TRUE(
        canTransition(ApplicationState::Ready, ApplicationState::ShuttingDown));
    EXPECT_TRUE(
        canTransition(ApplicationState::Ready, ApplicationState::Failed));

    EXPECT_TRUE(
        canTransition(ApplicationState::Running, ApplicationState::ShuttingDown));
    EXPECT_TRUE(
        canTransition(ApplicationState::Running, ApplicationState::Failed));

    EXPECT_TRUE(
        canTransition(ApplicationState::ShuttingDown, ApplicationState::Stopped));
    EXPECT_TRUE(
        canTransition(ApplicationState::Failed, ApplicationState::Stopped));
    EXPECT_FALSE(
        canTransition(ApplicationState::Stopped, ApplicationState::Initializing));
}

TEST_F(LifecycleTests, PerformsValidTransitions)
{
    ApplicationLifecycle lifecycle;

    ASSERT_TRUE(lifecycle.beginInitialization());
    EXPECT_EQ(lifecycle.state(), ApplicationState::Initializing);
    EXPECT_TRUE(lifecycle.isInitializing());

    ASSERT_TRUE(lifecycle.initialize("first", succeed));
    EXPECT_EQ(lifecycle.initializedStepCount(), std::size_t{1});

    ASSERT_TRUE(lifecycle.markReady());
    EXPECT_EQ(lifecycle.state(), ApplicationState::Ready);
    EXPECT_TRUE(lifecycle.isReady());

    ASSERT_TRUE(lifecycle.markRunning());
    EXPECT_EQ(lifecycle.state(), ApplicationState::Running);
    EXPECT_TRUE(lifecycle.isRunning());

    EXPECT_TRUE(lifecycle.requestShutdown());
    EXPECT_EQ(lifecycle.state(), ApplicationState::ShuttingDown);
    EXPECT_TRUE(lifecycle.isShuttingDown());

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);
    EXPECT_TRUE(lifecycle.isStopped());
    EXPECT_EQ(lifecycle.initializedStepCount(), std::size_t{0});
}

TEST_F(LifecycleTests, RejectsInvalidTransitions)
{
    {
        ApplicationLifecycle lifecycle;

        const auto ready = lifecycle.markReady();
        EXPECT_FALSE(ready);
        EXPECT_EQ(ready.error().code(), ErrorCode::InternalFailure);
        EXPECT_EQ(lifecycle.state(), ApplicationState::Uninitialized);
    }

    {
        ApplicationLifecycle lifecycle;

        ASSERT_TRUE(lifecycle.beginInitialization());

        EXPECT_FALSE(lifecycle.beginInitialization());
        EXPECT_EQ(lifecycle.state(), ApplicationState::Initializing);

        EXPECT_FALSE(lifecycle.markRunning());
        EXPECT_EQ(lifecycle.state(), ApplicationState::Initializing);

        EXPECT_FALSE(lifecycle.requestShutdown());
        EXPECT_EQ(lifecycle.state(), ApplicationState::Initializing);

        ASSERT_TRUE(lifecycle.markReady());

        EXPECT_FALSE(lifecycle.markReady());
        EXPECT_EQ(lifecycle.state(), ApplicationState::Ready);

        ASSERT_TRUE(lifecycle.markRunning());

        EXPECT_FALSE(lifecycle.markRunning());
        EXPECT_EQ(lifecycle.state(), ApplicationState::Running);

        EXPECT_TRUE(lifecycle.requestShutdown());
        EXPECT_FALSE(lifecycle.requestShutdown());
        EXPECT_EQ(lifecycle.state(), ApplicationState::ShuttingDown);

        EXPECT_FALSE(lifecycle.markRunning());

        EXPECT_TRUE(lifecycle.completeShutdown());

        EXPECT_FALSE(lifecycle.beginInitialization());
        EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);
    }
}

TEST_F(LifecycleTests, RunsStepsInOrderAndCleansUpInReverse)
{
    std::vector<std::string> startupOrder;
    std::vector<std::string> cleanupOrder;

    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());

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

        ASSERT_TRUE(result);
    }

    EXPECT_EQ(lifecycle.initializedStepCount(), std::size_t{3});

    ASSERT_TRUE(lifecycle.markReady());
    ASSERT_TRUE(lifecycle.markRunning());
    EXPECT_TRUE(lifecycle.requestShutdown());
    EXPECT_TRUE(lifecycle.completeShutdown());

    EXPECT_EQ(startupOrder, (std::vector<std::string>{"one", "two", "three"}));
    EXPECT_EQ(cleanupOrder, (std::vector<std::string>{"three", "two", "one"}));
}

TEST_F(LifecycleTests, StopsAtFirstFailedStep)
{
    std::vector<std::string> cleanupOrder;

    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());

    ASSERT_TRUE(lifecycle.initialize("first", succeed, [&cleanupOrder]() {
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

    ASSERT_FALSE(failure);
    EXPECT_EQ(failure.error().code(), ErrorCode::FileNotFound);
    EXPECT_EQ(lifecycle.state(), ApplicationState::Failed);
    EXPECT_TRUE(lifecycle.hasFailed());
    EXPECT_TRUE(lifecycle.hasFailure());

    const Error *stored = lifecycle.failure();
    ASSERT_NE(stored, nullptr);
    EXPECT_EQ(stored->code(), ErrorCode::FileNotFound);
    EXPECT_EQ(stored->category(), ErrorCategory::FileSystem);
    EXPECT_EQ(stored->severity(), ErrorSeverity::Recoverable);
    EXPECT_EQ(std::string(stored->module()), "test");
    EXPECT_EQ(std::string(stored->detail()), "detail");
    EXPECT_NE(stored->context().find("second"), std::string_view::npos);

    // Only the successful step is recorded for cleanup.
    EXPECT_EQ(lifecycle.initializedStepCount(), std::size_t{1});

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(cleanupOrder, (std::vector<std::string>{"first"}));
    EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);
}

TEST_F(LifecycleTests, CleansUpOnlyInitializedComponentsAfterFailure)
{
    int cleanupCount = 0;

    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());
    ASSERT_TRUE(lifecycle.initialize("one", succeed, [&cleanupCount]() {
        ++cleanupCount;
    }));

    const auto failed = lifecycle.initialize("two", []() {
        return Result<void>::failure(
            makeError(ErrorCode::InternalFailure, "boom"));
    });

    ASSERT_FALSE(failed);
    EXPECT_TRUE(lifecycle.hasFailed());

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(cleanupCount, 1);
}

TEST_F(LifecycleTests, CleansUpInReverseOrder)
{
    std::vector<int> cleanupOrder;

    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());

    for (int index = 1; index <= 4; ++index)
    {
        const auto result = lifecycle.initialize(
            "step-" + std::to_string(index), succeed,
            [&cleanupOrder, index]() { cleanupOrder.push_back(index); });

        ASSERT_TRUE(result);
    }

    ASSERT_TRUE(lifecycle.markReady());
    EXPECT_TRUE(lifecycle.requestShutdown());
    EXPECT_TRUE(lifecycle.completeShutdown());

    EXPECT_EQ(cleanupOrder, (std::vector<int>{4, 3, 2, 1}));
}

TEST_F(LifecycleTests, ShutdownIsIdempotent)
{
    int cleanupCount = 0;

    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());
    ASSERT_TRUE(lifecycle.initialize("one", succeed, [&cleanupCount]() {
        ++cleanupCount;
    }));
    ASSERT_TRUE(lifecycle.markReady());
    ASSERT_TRUE(lifecycle.markRunning());

    EXPECT_TRUE(lifecycle.requestShutdown());
    EXPECT_FALSE(lifecycle.requestShutdown());
    EXPECT_EQ(lifecycle.state(), ApplicationState::ShuttingDown);

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(cleanupCount, 1);

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);
}

TEST_F(LifecycleTests, ShutsDownAfterInitializationFailure)
{
    int cleanupCount = 0;

    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());
    ASSERT_TRUE(lifecycle.initialize("one", succeed, [&cleanupCount]() {
        ++cleanupCount;
    }));

    const auto failed = lifecycle.initialize("two", []() {
        return Result<void>::failure(
            makeError(ErrorCode::InternalFailure, "boom"));
    });

    ASSERT_FALSE(failed);
    EXPECT_TRUE(lifecycle.hasFailed());

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(cleanupCount, 1);
}

TEST_F(LifecycleTests, PreservesErrorCodeAndContext)
{
    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());

    const auto result = lifecycle.initialize("media loading", []() {
        return Result<void>::failure(
            makeError(ErrorCode::FileAccessDenied, "Cannot read media")
                .withModule("media")
                .withDetail("access denied")
                .withContext("while opening clip 3"));
    });

    ASSERT_FALSE(result);

    const Error &returned = result.error();
    EXPECT_EQ(returned.code(), ErrorCode::FileAccessDenied);
    EXPECT_EQ(returned.category(), ErrorCategory::FileSystem);
    EXPECT_EQ(std::string(returned.module()), "media");
    EXPECT_EQ(std::string(returned.detail()), "access denied");
    EXPECT_NE(returned.context().find("while opening clip 3"),
              std::string_view::npos);
    EXPECT_NE(returned.context().find("media loading"), std::string_view::npos);

    const Error *stored = lifecycle.failure();
    ASSERT_NE(stored, nullptr);
    EXPECT_EQ(stored->code(), returned.code());
    EXPECT_EQ(stored->category(), returned.category());
    EXPECT_EQ(stored->context(), returned.context());
}

TEST_F(LifecycleTests, ConvertsStartupExceptions)
{
    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());

    const auto result = lifecycle.initialize("throwing", []() -> Result<void> {
        throw std::runtime_error("startup exploded");
    });

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::InternalFailure);
    EXPECT_EQ(result.error().category(), ErrorCategory::Internal);
    EXPECT_EQ(result.error().severity(), ErrorSeverity::Internal);
    EXPECT_NE(result.error().message().find("startup exploded"),
              std::string_view::npos);
    EXPECT_EQ(lifecycle.state(), ApplicationState::Failed);

    EXPECT_TRUE(lifecycle.completeShutdown());
}

TEST_F(LifecycleTests, ContinuesCleanupAfterCleanupFailure)
{
    int completedCleanups = 0;

    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());
    ASSERT_TRUE(lifecycle.initialize("one", succeed, [&completedCleanups]() {
        ++completedCleanups;
    }));
    ASSERT_TRUE(lifecycle.initialize("two", succeed, []() {
        throw std::runtime_error("cleanup exploded");
    }));

    ASSERT_TRUE(lifecycle.markReady());
    EXPECT_TRUE(lifecycle.requestShutdown());

    // Reverse order runs "two" first; it throws, but "one" must still run.
    EXPECT_FALSE(lifecycle.completeShutdown());
    EXPECT_EQ(completedCleanups, 1);
    EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(completedCleanups, 1);
}

TEST_F(LifecycleTests, RecordsFailureAfterReady)
{
    ApplicationLifecycle lifecycle;
    ASSERT_TRUE(lifecycle.beginInitialization());
    ASSERT_TRUE(lifecycle.markReady());
    EXPECT_EQ(lifecycle.state(), ApplicationState::Ready);

    lifecycle.recordFailure(
        makeError(ErrorCode::InvalidProject, "invalid project"));

    EXPECT_EQ(lifecycle.state(), ApplicationState::Failed);
    EXPECT_TRUE(lifecycle.hasFailure());

    const Error *stored = lifecycle.failure();
    ASSERT_NE(stored, nullptr);
    EXPECT_EQ(stored->code(), ErrorCode::InvalidProject);

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);
}

TEST_F(LifecycleTests, ShutsDownFromUninitializedState)
{
    ApplicationLifecycle lifecycle;

    EXPECT_TRUE(lifecycle.completeShutdown());
    EXPECT_EQ(lifecycle.state(), ApplicationState::Stopped);
    EXPECT_TRUE(lifecycle.completeShutdown());
}

TEST_F(LifecycleTests, ProvidesApplicationMetadata)
{
    const ApplicationMetadata metadata = applicationMetadata();

    EXPECT_EQ(metadata.name, std::string_view("Keymist"));
    EXPECT_FALSE(metadata.version.empty());
    EXPECT_FALSE(metadata.buildType.empty());
    EXPECT_TRUE(metadata.organization.empty());
}

TEST_F(LifecycleTests, DefinesStableExitCodes)
{
    EXPECT_EQ(static_cast<int>(ApplicationExitCode::Success), 0);
    EXPECT_EQ(static_cast<int>(ApplicationExitCode::StartupFailure), 1);
    EXPECT_EQ(static_cast<int>(ApplicationExitCode::UnexpectedFailure), 2);
    EXPECT_EQ(static_cast<int>(ApplicationExitCode::ShutdownFailure), 3);
    EXPECT_EQ(keymist::toString(ApplicationExitCode::Success),
              std::string_view("Success"));
}

} // namespace
