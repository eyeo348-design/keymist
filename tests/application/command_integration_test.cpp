#include "ApplicationTestSupport.h"

#include "TemporaryDirectory.h"

#include "keymist/application/ProjectSession.h"
#include "keymist/application/TimelineService.h"
#include "keymist/commands/CommandContext.h"
#include "keymist/commands/CommandId.h"
#include "keymist/commands/CommandMetadata.h"
#include "keymist/commands/CommandRegistry.h"
#include "keymist/commands/CommandShortcut.h"
#include "keymist/core/errors/ErrorCode.h"
#include "keymist/core/types/Ids.h"

#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace keymist::application
{
namespace
{

using core::errors::ErrorCode;
using core::errors::Result;
using core::types::SequenceId;
using core::types::Version;
using keymist::commands::CommandAvailability;
using keymist::commands::CommandAvailabilityProvider;
using keymist::commands::CommandCategory;
using keymist::commands::CommandContext;
using keymist::commands::CommandDefinition;
using keymist::commands::CommandHandler;
using keymist::commands::CommandId;
using keymist::commands::CommandMetadata;
using keymist::commands::CommandRegistry;
using keymist::test::TemporaryDirectory;
using test_support::wallClock;

TEST(CommandIntegrationTest, CommandHandlerCoordinatesTimelineServiceThroughExplicitReference)
{
    TemporaryDirectory directory("keymist-application-command");
    project::WallClockTime now = wallClock(1700000000);
    ProjectSession session(Version{0, 1, 0},
                           [&now]() { return now; });
    ASSERT_TRUE(session.createNew("Command Project"));
    ASSERT_TRUE(session.saveAs(directory.path() / "command.keymist"));
    ASSERT_FALSE(session.isModified());

    TimelineService timeline(session);

    const auto commandIdParsed = CommandId::parse("timeline.sequence.add");
    ASSERT_TRUE(commandIdParsed);
    const CommandId commandId = commandIdParsed.value();

    std::optional<SequenceId> lastAdded;
    int handlerCalls = 0;

    const CommandMetadata metadata{
        commandId, "Add Sequence",
        "Adds a sequence through the timeline service.",
        CommandCategory::Application, std::nullopt, std::nullopt,
        commands::ShortcutScope::Application, CommandContext::application(),
        false};
    CommandAvailabilityProvider availability =
        [&session](const CommandContext &) {
            return session.hasProject()
                       ? CommandAvailability::available()
                       : CommandAvailability::unavailable(
                             "Open a project before adding sequences");
        };
    CommandHandler handler =
        [&timeline, &lastAdded, &handlerCalls]() -> Result<void> {
        ++handlerCalls;
        AddSequenceRequest request;
        request.name = "Command Sequence";
        auto added = timeline.addSequence(request);

        if (!added)
        {
            return Result<void>::failure(added.error());
        }

        lastAdded = added.value();
        return Result<void>::success();
    };

    CommandRegistry registry;
    ASSERT_TRUE(registry.registerCommand(
        CommandDefinition{metadata, availability, handler}));

    const CommandContext context = CommandContext::application();
    const auto executable = registry.execute(commandId, context);
    ASSERT_TRUE(executable) << executable.error().format();
    EXPECT_EQ(handlerCalls, 1);
    ASSERT_TRUE(lastAdded.has_value());
    ASSERT_NE(session.project()->findSequence(*lastAdded), nullptr);
    EXPECT_EQ(session.project()->findSequence(*lastAdded)->name(),
              "Command Sequence");
    EXPECT_TRUE(session.isModified());

    // A service failure propagates through the command result without the
    // command duplicating service behavior.
    ASSERT_TRUE(session.save());
    const project::ProjectDocument before = *session.project();

    const auto secondIdParsed = CommandId::parse("timeline.sequence.remove");
    ASSERT_TRUE(secondIdParsed);
    const CommandMetadata removeMetadata{
        secondIdParsed.value(), "Remove Sequence",
        "Removes an unknown sequence to test errors.",
        CommandCategory::Application, std::nullopt, std::nullopt,
        commands::ShortcutScope::Application, CommandContext::application(),
        false};
    CommandHandler removeHandler = [&timeline]() -> Result<void> {
        const auto unknown = SequenceId::generate();
        if (!unknown)
        {
            return Result<void>::failure(unknown.error());
        }
        auto removed = timeline.removeSequence(unknown.value());
        if (!removed)
        {
            return Result<void>::failure(removed.error());
        }
        return Result<void>::success();
    };
    ASSERT_TRUE(registry.registerCommand(
        CommandDefinition{removeMetadata, {}, removeHandler}));

    const auto failed = registry.execute(secondIdParsed.value(), context);
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(*session.project(), before);
    EXPECT_FALSE(session.isModified());
}

TEST(CommandIntegrationTest, AvailabilityGatePreventsServiceInvocationWhenNoProjectOpen)
{
    ProjectSession session(Version{0, 1, 0}, []() { return wallClock(1); });
    TimelineService timeline(session);

    const auto idParsed = CommandId::parse("timeline.sequence.add");
    ASSERT_TRUE(idParsed);
    const CommandMetadata metadata{
        idParsed.value(), "Add Sequence", "Requires an open project.",
        CommandCategory::Application, std::nullopt, std::nullopt,
        commands::ShortcutScope::Application, CommandContext::application(),
        false};

    int calls = 0;
    CommandAvailabilityProvider availability = [&session](const CommandContext &) {
        return session.hasProject()
                   ? CommandAvailability::available()
                   : CommandAvailability::unavailable("No project open");
    };
    CommandHandler handler = [&timeline, &calls]() -> Result<void> {
        ++calls;
        auto added = timeline.addSequence({"Sequence", std::nullopt});
        if (!added)
        {
            return Result<void>::failure(added.error());
        }
        return Result<void>::success();
    };

    CommandRegistry registry;
    ASSERT_TRUE(registry.registerCommand(
        CommandDefinition{metadata, availability, handler}));

    const auto available =
        registry.availability(idParsed.value(), CommandContext::application());
    ASSERT_TRUE(available);
    EXPECT_FALSE(available.value().isAvailable);

    const auto rejected =
        registry.execute(idParsed.value(), CommandContext::application());
    ASSERT_FALSE(rejected);
    EXPECT_EQ(rejected.error().code(), ErrorCode::CommandUnavailable);
    EXPECT_EQ(calls, 0);
}

} // namespace
} // namespace keymist::application
