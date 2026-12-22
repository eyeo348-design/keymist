#include "keymist/commands/CommandRegistry.h"

#include "keymist/core/errors/Error.h"
#include "keymist/core/errors/ErrorCode.h"

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using keymist::commands::CommandAvailability;
using keymist::commands::CommandAvailabilityProvider;
using keymist::commands::CommandCategory;
using keymist::commands::CommandContext;
using keymist::commands::CommandDefinition;
using keymist::commands::CommandHandler;
using keymist::commands::CommandId;
using keymist::commands::CommandMetadata;
using keymist::commands::CommandRegistry;
using keymist::commands::Key;
using keymist::commands::KeyModifier;
using keymist::commands::Shortcut;
using keymist::commands::ShortcutScope;
using keymist::core::errors::ErrorCategory;
using keymist::core::errors::ErrorCode;
using keymist::core::errors::ErrorSeverity;
using keymist::core::errors::Result;
using keymist::core::errors::makeError;

CommandId parseId(std::string_view text)
{
    auto parsed = CommandId::parse(text);
    if (!parsed)
    {
        throw std::runtime_error("test command identifier was unexpectedly invalid");
    }

    return std::move(parsed).value();
}

CommandMetadata makeMetadata(
    const CommandId &id, std::string name = "Test command",
    std::string description = "A test command.",
    std::optional<Shortcut> shortcut = std::nullopt,
    ShortcutScope scope = ShortcutScope::Application,
    CommandContext requiredContext = CommandContext::none(),
    bool checkable = false,
    CommandCategory category = CommandCategory::Application)
{
    return CommandMetadata{id,
                           std::move(name),
                           std::move(description),
                           category,
                           std::nullopt,
                           shortcut,
                           scope,
                           requiredContext,
                           checkable};
}

CommandDefinition makeDefinition(const CommandId &id, CommandHandler handler,
                                 CommandAvailabilityProvider availability,
                                 CommandMetadata metadata)
{
    (void)id;
    return CommandDefinition{std::move(metadata), std::move(availability),
                             std::move(handler)};
}

CommandDefinition makeDefinition(const CommandId &id, CommandHandler handler,
                                 CommandAvailabilityProvider availability)
{
    return makeDefinition(id, std::move(handler), std::move(availability),
                          makeMetadata(id));
}

CommandDefinition makeDefinition(const CommandId &id, CommandHandler handler)
{
    return makeDefinition(id, std::move(handler), {}, makeMetadata(id));
}

TEST(CommandRegistryTests, RegistersLooksUpAndOrdersCommandsDeterministically)
{
    CommandRegistry registry;

    const CommandId secondId = parseId("application.exit");
    const CommandId firstId = parseId("application.settings.open");

    int calls = 0;

    const auto second = registry.registerCommand(makeDefinition(
        secondId, [&calls]() {
            ++calls;
            return Result<void>::success();
        },
        {},
        makeMetadata(secondId, "Exit", "Exit the application.",
                     Shortcut{Key::Q, KeyModifier::Control},
                     ShortcutScope::Application,
                     CommandContext::application())));

    ASSERT_TRUE(second);

    const auto first = registry.registerCommand(makeDefinition(
        firstId, [&calls]() {
            ++calls;
            return Result<void>::success();
        },
        [](const CommandContext &) {
            return CommandAvailability::available();
        },
        makeMetadata(firstId, "Settings...", "Open settings.",
                     Shortcut{Key::Comma, KeyModifier::Control},
                     ShortcutScope::Application,
                     CommandContext::application())));

    ASSERT_TRUE(first);

    EXPECT_TRUE(registry.contains(secondId));
    EXPECT_TRUE(registry.contains(firstId));

    const auto metadata = registry.metadata(firstId);
    ASSERT_TRUE(metadata);
    EXPECT_EQ(metadata.value().id, firstId);
    EXPECT_EQ(metadata.value().name, "Settings...");
    EXPECT_EQ(metadata.value().description, "Open settings.");
    EXPECT_EQ(metadata.value().category, CommandCategory::Application);
    EXPECT_FALSE(metadata.value().checkable);
    EXPECT_EQ(metadata.value().requiredContext, CommandContext::application());
    EXPECT_EQ(registry.shortcutFor(firstId),
              (Shortcut{Key::Comma, KeyModifier::Control}));

    const std::vector<CommandId> ids = registry.commandIds();
    ASSERT_EQ(ids.size(), std::size_t{2});
    EXPECT_EQ(ids[0], secondId);
    EXPECT_EQ(ids[1], firstId);

    EXPECT_EQ(registry.findShortcut(
                  Shortcut{Key::Comma, KeyModifier::Control}),
              firstId);
    EXPECT_EQ(registry.findShortcut(Shortcut{Key::Q, KeyModifier::Control}),
              secondId);
}

TEST(CommandRegistryTests, RejectsDuplicateRegistrationWithoutReplacingOriginal)
{
    CommandRegistry registry;
    const CommandId id = parseId("application.duplicate");

    int originalCalls = 0;
    int duplicateCalls = 0;

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        id, [&originalCalls]() {
            ++originalCalls;
            return Result<void>::success();
        },
        {}, makeMetadata(id, "Original", "Original description."))));

    const auto duplicate = registry.registerCommand(makeDefinition(
        id, [&duplicateCalls]() {
            ++duplicateCalls;
            return Result<void>::success();
        },
        {}, makeMetadata(id, "Replacement", "Replacement description.")));

    ASSERT_FALSE(duplicate);
    EXPECT_EQ(duplicate.error().code(), ErrorCode::CommandAlreadyRegistered);
    EXPECT_EQ(duplicate.error().category(), ErrorCategory::Command);
    EXPECT_EQ(duplicate.error().severity(), ErrorSeverity::Recoverable);
    EXPECT_EQ(std::string(duplicate.error().module()), "commands");
    EXPECT_TRUE(duplicate.error().hasDetail());

    const auto metadata = registry.metadata(id);
    ASSERT_TRUE(metadata);
    EXPECT_EQ(metadata.value().name, "Original");

    ASSERT_TRUE(registry.execute(id, CommandContext::none()));
    EXPECT_EQ(originalCalls, 1);
    EXPECT_EQ(duplicateCalls, 0);
}

TEST(CommandRegistryTests, RejectsInvalidDefinitionsWithoutChangingRegistry)
{
    CommandRegistry registry;
    const CommandId id = parseId("application.invalid");

    CommandDefinition emptyName =
        makeDefinition(id, []() { return Result<void>::success(); });
    emptyName.metadata.name.clear();
    EXPECT_FALSE(registry.registerCommand(std::move(emptyName)));

    CommandDefinition emptyDescription =
        makeDefinition(id, []() { return Result<void>::success(); });
    emptyDescription.metadata.description.clear();
    EXPECT_FALSE(registry.registerCommand(std::move(emptyDescription)));

    CommandDefinition unknownCategory = makeDefinition(
        id, []() { return Result<void>::success(); },
        {}, makeMetadata(id, "Name", "Description", std::nullopt,
                         ShortcutScope::Application, CommandContext::none(),
                         false, static_cast<CommandCategory>(999)));
    EXPECT_FALSE(registry.registerCommand(std::move(unknownCategory)));

    CommandDefinition unknownScope = makeDefinition(
        id, []() { return Result<void>::success(); },
        {}, makeMetadata(id, "Name", "Description", std::nullopt,
                         static_cast<ShortcutScope>(99)));
    EXPECT_FALSE(registry.registerCommand(std::move(unknownScope)));

    CommandDefinition noHandler =
        CommandDefinition{makeMetadata(id), {}, {}};
    EXPECT_FALSE(registry.registerCommand(std::move(noHandler)));

    CommandDefinition invalidShortcut = makeDefinition(
        id, []() { return Result<void>::success(); },
        {}, makeMetadata(id, "Name", "Description", Shortcut{}));
    EXPECT_FALSE(registry.registerCommand(std::move(invalidShortcut)));

    EXPECT_FALSE(registry.contains(id));
    EXPECT_TRUE(registry.commandIds().empty());

    // The ID remains available after every rejected definition.
    ASSERT_TRUE(registry.registerCommand(
        makeDefinition(id, []() { return Result<void>::success(); })));
}

TEST(CommandRegistryTests, ExecutesRepeatedlyAndValidatesBeforeRunningHandler)
{
    CommandRegistry registry;
    const CommandId id = parseId("application.repeat");

    int availabilityCalls = 0;
    int handlerCalls = 0;
    std::string order;

    ASSERT_TRUE((registry.registerCommand(makeDefinition(
        id,
        [&handlerCalls, &order]() {
            ++handlerCalls;
            order.push_back('H');
            return Result<void>::success();
        },
        [&availabilityCalls, &order](const CommandContext &context) {
            EXPECT_TRUE(context.contains(
                keymist::commands::CommandContextKind::Application));
            ++availabilityCalls;
            order.push_back('A');
            return CommandAvailability::available();
        },
        makeMetadata(id, "Repeat", "Runs repeatedly.", std::nullopt,
                     ShortcutScope::Application,
                     CommandContext::application())))));

    ASSERT_TRUE(registry.execute(id, CommandContext::application()));
    ASSERT_TRUE(registry.execute(id, CommandContext::application()));
    EXPECT_EQ(handlerCalls, 2);
    EXPECT_EQ(availabilityCalls, 2);
    EXPECT_EQ(order, "AHAH");
}

TEST(CommandRegistryTests, PreservesExpectedFailuresAndContainsExceptions)
{
    CommandRegistry registry;
    const CommandId expectedId = parseId("application.expected_failure");
    const CommandId throwingId = parseId("application.throwing");

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        expectedId, []() {
            return Result<void>::failure(
                makeError(ErrorCode::ResourceUnavailable,
                          "The target is unavailable"));
        })));

    const auto expected = registry.execute(expectedId, CommandContext::none());
    ASSERT_FALSE(expected);
    EXPECT_EQ(expected.error().code(), ErrorCode::ResourceUnavailable);
    EXPECT_EQ(expected.error().category(), ErrorCategory::General);
    EXPECT_EQ(expected.error().message(), "The target is unavailable");
    EXPECT_NE(std::string(expected.error().context()).find(
                  "application.expected_failure"),
              std::string::npos);

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        throwingId,
        []() -> Result<void> {
            throw std::runtime_error("unexpected handler failure");
        })));

    const auto thrown = registry.execute(throwingId, CommandContext::none());
    ASSERT_FALSE(thrown);
    EXPECT_EQ(thrown.error().code(), ErrorCode::InternalFailure);
    EXPECT_EQ(thrown.error().category(), ErrorCategory::Internal);
    EXPECT_EQ(thrown.error().severity(), ErrorSeverity::Internal);
    EXPECT_EQ(std::string(thrown.error().module()), "commands");
    EXPECT_NE(std::string(thrown.error().context()).find(
                  "application.throwing"),
              std::string::npos);
}

TEST(CommandRegistryTests, RejectsInvalidContextAndUnavailableExecution)
{
    CommandRegistry registry;
    const CommandId contextId = parseId("application.needs_context");
    const CommandId unavailableId = parseId("application.unavailable");

    int availabilityCalls = 0;
    int contextHandlerCalls = 0;
    int unavailableHandlerCalls = 0;

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        contextId,
        [&contextHandlerCalls]() {
            ++contextHandlerCalls;
            return Result<void>::success();
        },
        [&availabilityCalls](const CommandContext &) {
            ++availabilityCalls;
            return CommandAvailability::available();
        },
        makeMetadata(contextId, "Needs context", "Requires application context.",
                     std::nullopt, ShortcutScope::Application,
                     CommandContext::application()))));

    const auto inactive =
        registry.availability(contextId, CommandContext::none());
    ASSERT_TRUE(inactive);
    EXPECT_FALSE(inactive.value().isAvailable);
    EXPECT_FALSE(inactive.value().reason.empty());

    const auto invalidContext =
        registry.execute(contextId, CommandContext::none());
    ASSERT_FALSE(invalidContext);
    EXPECT_EQ(invalidContext.error().code(), ErrorCode::CommandInvalidContext);
    EXPECT_EQ(invalidContext.error().category(), ErrorCategory::Command);
    EXPECT_EQ(contextHandlerCalls, 0);
    EXPECT_EQ(availabilityCalls, 0);

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        unavailableId,
        [&unavailableHandlerCalls]() {
            ++unavailableHandlerCalls;
            return Result<void>::success();
        },
        [](const CommandContext &) {
            return CommandAvailability::unavailable("The document is read-only");
        },
        makeMetadata(unavailableId, "Unavailable", "Currently unavailable.", {},
                     ShortcutScope::Application, CommandContext::none(), true))));

    const auto unavailable =
        registry.availability(unavailableId, CommandContext::none());
    ASSERT_TRUE(unavailable);
    EXPECT_FALSE(unavailable.value().isAvailable);
    EXPECT_FALSE(unavailable.value().checked);
    EXPECT_EQ(unavailable.value().reason, "The document is read-only");

    const auto rejected =
        registry.execute(unavailableId, CommandContext::none());
    ASSERT_FALSE(rejected);
    EXPECT_EQ(rejected.error().code(), ErrorCode::CommandUnavailable);
    EXPECT_EQ(rejected.error().category(), ErrorCategory::Command);
    EXPECT_NE(std::string(rejected.error().detail()).find(
                  "The document is read-only"),
              std::string::npos);
    EXPECT_EQ(unavailableHandlerCalls, 0);

    // Execution succeeded in the required context without an availability
    // failure.
    ASSERT_TRUE(registry.execute(contextId, CommandContext::application()));
    EXPECT_EQ(contextHandlerCalls, 1);
    EXPECT_EQ(availabilityCalls, 1);
}

TEST(CommandRegistryTests, NormalizesCheckStateAndContainsAvailabilityExceptions)
{
    CommandRegistry registry;
    const CommandId checkedId = parseId("application.checked");
    const CommandId checkedPlainId = parseId("application.checked_plain");
    const CommandId checkExceptionId = parseId("application.checked_throws");

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        checkedId, []() { return Result<void>::success(); },
        [](const CommandContext &) {
            return CommandAvailability{true, true, {}};
        },
        makeMetadata(checkedId, "Checked", "Checkable command.", std::nullopt,
                     ShortcutScope::Application, CommandContext::none(), true))));

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        checkedPlainId, []() { return Result<void>::success(); },
        [](const CommandContext &) {
            return CommandAvailability{true, true, {}};
        },
        makeMetadata(checkedPlainId, "Plain", "Not checkable.", std::nullopt,
                     ShortcutScope::Application, CommandContext::none(), false))));

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        checkExceptionId, []() { return Result<void>::success(); },
        [](const CommandContext &) -> CommandAvailability {
            throw std::runtime_error("availability provider failed");
        })));

    const auto checked =
        registry.availability(checkedId, CommandContext::none());
    ASSERT_TRUE(checked);
    EXPECT_TRUE(checked.value().isAvailable);
    EXPECT_TRUE(checked.value().checked);

    const auto plain =
        registry.availability(checkedPlainId, CommandContext::none());
    ASSERT_TRUE(plain);
    EXPECT_TRUE(plain.value().isAvailable);
    EXPECT_FALSE(plain.value().checked);

    const auto failed =
        registry.availability(checkExceptionId, CommandContext::none());
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error().code(), ErrorCode::InternalFailure);
    EXPECT_EQ(failed.error().category(), ErrorCategory::Internal);
    EXPECT_EQ(std::string(failed.error().module()), "commands");

    const auto executeFailed =
        registry.execute(checkExceptionId, CommandContext::none());
    ASSERT_FALSE(executeFailed);
    EXPECT_EQ(executeFailed.error().code(), ErrorCode::InternalFailure);
}

TEST(CommandRegistryTests, ReportsUnknownCommandsAndClosedRegistry)
{
    CommandRegistry registry;
    const CommandId missing = parseId("application.missing");

    EXPECT_FALSE(registry.contains(missing));

    const auto metadata = registry.metadata(missing);
    ASSERT_FALSE(metadata);
    EXPECT_EQ(metadata.error().code(), ErrorCode::CommandNotFound);
    EXPECT_EQ(metadata.error().category(), ErrorCategory::Command);

    const auto availability =
        registry.availability(missing, CommandContext::application());
    ASSERT_FALSE(availability);
    EXPECT_EQ(availability.error().code(), ErrorCode::CommandNotFound);

    const auto executed = registry.execute(missing, CommandContext::application());
    ASSERT_FALSE(executed);
    EXPECT_EQ(executed.error().code(), ErrorCode::CommandNotFound);

    const CommandId id = parseId("application.live");
    ASSERT_TRUE(registry.registerCommand(
        makeDefinition(id, []() { return Result<void>::success(); })));

    registry.shutdown();
    registry.shutdown();
    EXPECT_TRUE(registry.isShutdown());
    EXPECT_FALSE(registry.contains(id));
    EXPECT_TRUE(registry.commandIds().empty());
    EXPECT_FALSE(registry.shortcutFor(id));

    const auto closedMetadata = registry.metadata(id);
    ASSERT_FALSE(closedMetadata);
    EXPECT_EQ(closedMetadata.error().code(), ErrorCode::CommandRegistryClosed);

    const auto closedAvailability =
        registry.availability(id, CommandContext::none());
    ASSERT_FALSE(closedAvailability);
    EXPECT_EQ(closedAvailability.error().code(),
              ErrorCode::CommandRegistryClosed);

    const auto closedExecution = registry.execute(id, CommandContext::none());
    ASSERT_FALSE(closedExecution);
    EXPECT_EQ(closedExecution.error().code(), ErrorCode::CommandRegistryClosed);

    const auto closedRegistration = registry.registerCommand(
        makeDefinition(parseId("application.after_shutdown"),
                       []() { return Result<void>::success(); }));
    ASSERT_FALSE(closedRegistration);
    EXPECT_EQ(closedRegistration.error().code(),
              ErrorCode::CommandRegistryClosed);
}

TEST(CommandRegistryTests, SupportsNestedReentrantAndShutdownDuringExecution)
{
    CommandRegistry registry;
    const CommandId innerId = parseId("application.inner");
    const CommandId outerId = parseId("application.outer");
    const CommandId shuttingDownId = parseId("application.shutdown");

    int innerCalls = 0;
    int outerCalls = 0;
    bool innerSucceeded = false;
    Result<void> afterShutdown = Result<void>::success();

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        innerId, [&innerCalls]() {
            ++innerCalls;
            return Result<void>::success();
        })));

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        outerId, [&]() {
            ++outerCalls;
            const auto result =
                registry.execute(innerId, CommandContext::none());
            innerSucceeded = static_cast<bool>(result);
            return Result<void>::success();
        })));

    ASSERT_TRUE((registry.registerCommand(makeDefinition(
        shuttingDownId, [&registry, &afterShutdown]() {
            registry.shutdown();
            afterShutdown =
                registry.execute(parseId("application.inner"),
                                 CommandContext::none());
            return Result<void>::success();
        }))));

    ASSERT_TRUE(registry.execute(outerId, CommandContext::none()));
    ASSERT_TRUE(registry.execute(outerId, CommandContext::none()));

    EXPECT_EQ(outerCalls, 2);
    EXPECT_EQ(innerCalls, 2);
    EXPECT_TRUE(innerSucceeded);

    // The in-flight command keeps its own entry alive after shutdown() clears
    // the registry, and reports its own result. Later calls see a closed
    // registry.
    EXPECT_TRUE(registry.execute(shuttingDownId, CommandContext::none()));
    EXPECT_TRUE(registry.isShutdown());
    ASSERT_FALSE(afterShutdown);
    EXPECT_EQ(afterShutdown.error().code(), ErrorCode::CommandRegistryClosed);

    const auto tooLate = registry.execute(innerId, CommandContext::none());
    ASSERT_FALSE(tooLate);
    EXPECT_EQ(tooLate.error().code(), ErrorCode::CommandRegistryClosed);
}

TEST(CommandRegistryTests, RejectsSameScopeShortcutConflictsAtomically)
{
    CommandRegistry registry;
    const CommandId firstId = parseId("application.first_shortcut");
    const CommandId secondId = parseId("application.second_shortcut");

    const Shortcut shared{Key::K, KeyModifier::Control | KeyModifier::Shift};

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        firstId, []() { return Result<void>::success(); }, {},
        makeMetadata(firstId, "First", "First command.", shared))));

    const auto conflict = registry.registerCommand(makeDefinition(
        secondId, []() { return Result<void>::success(); }, {},
        makeMetadata(secondId, "Second", "Second command.", shared)));

    ASSERT_FALSE(conflict);
    EXPECT_EQ(conflict.error().code(), ErrorCode::CommandShortcutConflict);
    EXPECT_EQ(conflict.error().category(), ErrorCategory::Command);
    EXPECT_TRUE(conflict.error().hasDetail());
    EXPECT_FALSE(registry.contains(secondId));

    // The failed registration did not disturb the first binding.
    EXPECT_EQ(registry.shortcutFor(firstId), shared);
    EXPECT_EQ(registry.findShortcut(shared), firstId);

    // A different scope may reuse the chord; narrower active scopes win.
    const CommandId contextId = parseId("application.context_shortcut");
    const CommandId panelId = parseId("application.panel_shortcut");

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        contextId, []() { return Result<void>::success(); }, {},
        makeMetadata(contextId, "Context", "Context command.", shared,
                     ShortcutScope::Context))));
    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        panelId, []() { return Result<void>::success(); }, {},
        makeMetadata(panelId, "Panel", "Panel command.", shared,
                     ShortcutScope::Panel))));

    EXPECT_EQ(registry.findShortcut(shared, ShortcutScope::Application),
              firstId);
    EXPECT_EQ(registry.findShortcut(shared, ShortcutScope::Context), contextId);
    EXPECT_EQ(registry.findShortcut(shared, ShortcutScope::Panel), panelId);

    // A chord bound only at a narrower scope is not visible to broader active
    // scopes.
    const Shortcut contextOnly{Key::J, KeyModifier::Control};
    const CommandId contextOnlyId = parseId("application.context_only");
    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        contextOnlyId, []() { return Result<void>::success(); }, {},
        makeMetadata(contextOnlyId, "Context only", "Context only shortcut.",
                     contextOnly, ShortcutScope::Context))));

    EXPECT_FALSE(registry.findShortcut(contextOnly, ShortcutScope::Application));
    EXPECT_EQ(registry.findShortcut(contextOnly, ShortcutScope::Context),
              contextOnlyId);
    EXPECT_EQ(registry.findShortcut(contextOnly, ShortcutScope::Panel),
              contextOnlyId);
    EXPECT_FALSE(registry.findShortcut(Shortcut{}));
}

TEST(CommandRegistryTests, AppliesValidatesAndResetsShortcutOverrides)
{
    CommandRegistry registry;
    const CommandId firstId = parseId("application.first");
    const CommandId secondId = parseId("application.second");

    const Shortcut firstDefault{Key::A, KeyModifier::Control};
    const Shortcut secondDefault{Key::B, KeyModifier::Control};
    const Shortcut alternate{Key::C, KeyModifier::Control};
    const Shortcut third{Key::D, KeyModifier::Control};

    int firstCalls = 0;
    int secondCalls = 0;

    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        firstId, [&firstCalls]() {
            ++firstCalls;
            return Result<void>::success();
        },
        {}, makeMetadata(firstId, "First", "First command.", firstDefault))));
    ASSERT_TRUE(registry.registerCommand(makeDefinition(
        secondId, [&secondCalls]() {
            ++secondCalls;
            return Result<void>::success();
        },
        {}, makeMetadata(secondId, "Second", "Second command.", secondDefault))));

    // Reassigning within the same scope is checked against effective bindings.
    const auto invalid = registry.setShortcutOverride(firstId, Shortcut{});
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code(), ErrorCode::InvalidArgument);
    EXPECT_EQ(registry.shortcutFor(firstId), firstDefault);

    const auto conflict = registry.setShortcutOverride(secondId, firstDefault);
    ASSERT_FALSE(conflict);
    EXPECT_EQ(conflict.error().code(), ErrorCode::CommandShortcutConflict);
    EXPECT_EQ(registry.shortcutFor(secondId), secondDefault);

    ASSERT_TRUE(registry.setShortcutOverride(firstId, alternate));
    EXPECT_EQ(registry.shortcutFor(firstId), alternate);
    EXPECT_FALSE(registry.findShortcut(firstDefault));
    EXPECT_EQ(registry.findShortcut(alternate), firstId);

    // first's default is now free, so second may take it. Resetting first then
    // fails because restoring the default would conflict with second's override.
    ASSERT_TRUE(registry.setShortcutOverride(secondId, firstDefault));
    EXPECT_EQ(registry.findShortcut(firstDefault), secondId);

    const auto resetConflict = registry.resetShortcutOverride(firstId);
    ASSERT_FALSE(resetConflict);
    EXPECT_EQ(resetConflict.error().code(), ErrorCode::CommandShortcutConflict);
    EXPECT_EQ(registry.shortcutFor(firstId), alternate);
    EXPECT_EQ(registry.shortcutFor(secondId), firstDefault);

    ASSERT_TRUE(registry.setShortcutOverride(secondId, third));
    EXPECT_FALSE(registry.findShortcut(secondDefault));
    ASSERT_TRUE(registry.resetShortcutOverride(firstId));
    EXPECT_EQ(registry.shortcutFor(firstId), firstDefault);
    EXPECT_EQ(registry.findShortcut(firstDefault), firstId);

    ASSERT_TRUE(registry.resetShortcutOverride(secondId));
    EXPECT_EQ(registry.shortcutFor(secondId), secondDefault);

    // nullopt explicitly unbinds a command; reset restores its default.
    ASSERT_TRUE(registry.setShortcutOverride(firstId, std::nullopt));
    EXPECT_FALSE(registry.shortcutFor(firstId));
    EXPECT_FALSE(registry.findShortcut(firstDefault));
    ASSERT_TRUE(registry.resetShortcutOverride(firstId));
    EXPECT_EQ(registry.shortcutFor(firstId), firstDefault);

    // resetAll restores every default.
    ASSERT_TRUE(registry.setShortcutOverride(firstId, alternate));
    ASSERT_TRUE(registry.setShortcutOverride(secondId, third));
    registry.resetAllShortcutOverrides();
    EXPECT_EQ(registry.shortcutFor(firstId), firstDefault);
    EXPECT_EQ(registry.shortcutFor(secondId), secondDefault);

    // Overrides invoke the same handler; shortcuts do not duplicate behavior.
    ASSERT_TRUE(registry.execute(firstId, CommandContext::none()));
    ASSERT_TRUE(registry.execute(secondId, CommandContext::none()));
    EXPECT_EQ(firstCalls, 1);
    EXPECT_EQ(secondCalls, 1);

    const CommandId missing = parseId("application.missing_override");
    EXPECT_FALSE(registry.setShortcutOverride(missing, alternate));
    EXPECT_FALSE(registry.resetShortcutOverride(missing));

    registry.shutdown();
    EXPECT_FALSE(registry.setShortcutOverride(firstId, alternate));
    EXPECT_FALSE(registry.resetShortcutOverride(firstId));
}

} // namespace
