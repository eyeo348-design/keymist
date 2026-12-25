# Application lifecycle

Keymist uses one explicit lifecycle coordinator for the whole process. It owns
the startup order, the current application state, the cleanup actions for
components that initialized successfully, and the transition into shutdown. The
state machine is independent of Qt so it can be tested without a GUI. The Qt
application object, window, and platform paths remain in the application layer.

This document describes the implemented design. For the surrounding module
boundaries, see [Architecture overview](overview.md) and
[Project structure](PROJECT_STRUCTURE.md). For the systems it integrates with,
see [Logging system](LOGGING_SYSTEM.md) and
[Error handling](ERROR_HANDLING.md).

## 1. Lifecycle architecture

The implementation lives in `src/app` and is split into a Qt-independent library
and the Qt executable:

| Component | Location | Responsibility |
| --- | --- | --- |
| `ApplicationState` | `application/ApplicationState.h` | State enum, diagnostic names, and transition rules. |
| `ApplicationLifecycle` | `application/ApplicationLifecycle.h`, `.cpp` | Current state, ordered startup steps, first failure, and reverse-order cleanup. |
| `ApplicationExitCode` | `application/ApplicationExitCode.h` | Small process exit-code policy. |
| `ApplicationMetadata` | `application/ApplicationMetadata.h`, `.cpp` | Name, version, build type, and optional commit, compiled from CMake values. |
| `ApplicationPaths` | `application/ApplicationPaths.h`, `.cpp` | Per-user data, configuration, cache, and log locations through Qt. |
| `ConfigurationService` | `configuration/ConfigurationService.h`, `.cpp` | Qt Core infrastructure adapter implementing the Qt-free `application::ApplicationSettingsGateway` over `keymist.ini`; its public header exposes no Qt types. |
| `Application` | `application/Application.h`, `.cpp` | `QApplication` subclass that runs the startup sequence, owns the configuration adapter, application services, command registry, and window, converts Qt geometry bytes at the boundary, enters the event loop, and coordinates shutdown. |
| `main` | `main.cpp` | Thin process boundary and last-resort exception handler. |

`keymist_lifecycle` is a small static library containing the Qt-independent
pieces. It links only `keymist_core` and the shared compile options, so its
tests run without Qt. The library is built whenever the application or the
tests are enabled, including with `KEYMIST_BUILD_APP=OFF`. The `keymist`
executable links `keymist_lifecycle`, `keymist_ui`, and Qt.

Ownership is deliberately simple:

```text
main()
  |
  v
Application (QApplication)
  |-- ApplicationLifecycle   state, ordered steps, cleanup stack
  |-- ApplicationPaths       resolved once at startup
  |-- ConfigurationService   owned by unique_ptr; Qt Core gateway adapter over keymist.ini
  |-- ApplicationServices    owned by unique_ptr; project session, probe pool, media import, timeline
  |-- CommandRegistry        owned by unique_ptr; registered commands and shortcuts
  |-- ui::MainWindow         owned by unique_ptr; adapts commands to Qt actions
  |-- Logger                 existing process-wide logging facade
  `-- ErrorHandler           value-based reporting, no initialization
```

There is no service locator, dependency-injection container, plugin system, or
global application-state variable. `Application` owns one `ApplicationLifecycle`
and passes explicit work to it. Core remains independent of Qt and of the
application layer.

The lifecycle class is not a generic framework. It provides exactly three
things:

1. a checked state machine;
2. an ordered list of named startup actions;
3. a cleanup stack populated only by successful actions.

## 2. Application states

`ApplicationState` is a strongly typed enum:

| State | Meaning |
| --- | --- |
| `Uninitialized` | The object exists, but startup has not begun. No component may be used. |
| `Initializing` | Startup steps are running. The main window is not visible. |
| `Ready` | Every required startup step succeeded. The window may be shown. |
| `Running` | The Qt event loop is active and the application is interactive. |
| `ShuttingDown` | Shutdown was requested. No new work should start; cleanup is due. |
| `Stopped` | Cleanup finished. Terminal state. |
| `Failed` | A required step or a later unrecoverable failure was recorded. Cleanup still runs. |

`state()` and the `is...()` helpers make the state inspectable. `failure()`
returns the first recorded `Error`, or `nullptr` when there is none.

## 3. State transition rules

```text
                    beginInitialization()
Uninitialized ---------------------------> Initializing
                                                |
                                markReady()     |     failure
                                                v        |
                                              Ready      |
                                                |        |
                              markRunning()     |        |
                                                v        |
                                             Running     |
                                                |        |
                          requestShutdown()     |        |
                                                v        |
                                          ShuttingDown   |
                                                |        |
                          completeShutdown()    |        | completeShutdown()
                                                v        v
                                              Stopped <--+
```

The checked transitions are:

| From | To | Operation |
| --- | --- | --- |
| `Uninitialized` | `Initializing` | `beginInitialization()` |
| `Initializing` | `Ready` | `markReady()` |
| `Initializing` | `Failed` | A startup action fails, or `recordFailure()` |
| `Ready` | `Running` | `markRunning()` |
| `Ready` | `ShuttingDown` | `requestShutdown()` |
| `Ready` | `Failed` | `recordFailure()` |
| `Running` | `ShuttingDown` | `requestShutdown()` |
| `Running` | `Failed` | `recordFailure()` |
| `ShuttingDown` | `Stopped` | `completeShutdown()` |
| `Failed` | `Stopped` | `completeShutdown()` |

Rules:

- An invalid transition returns a `Result<void>` error with
  `ErrorCode::InternalFailure`, category `Internal`, and the attempted
  transition in `detail()`. The state does not change.
- `requestShutdown()` is idempotent. It returns `true` only when the state
  actually changed to `ShuttingDown`; repeated calls and calls from `Failed`,
  `Stopped`, `Uninitialized`, or `Initializing` return `false`.
- `completeShutdown()` is the final teardown. It is idempotent, always ends in
  `Stopped`, and is the only operation allowed to finalize an `Uninitialized` or
  `Initializing` lifecycle. This is a safety net for early returns and
  exceptions.
- The application does not enter `Running` before every required startup step
  succeeds. The window is shown only after `Ready` and `Running`.

## 4. Startup sequence

`main()` constructs `Application` and calls `run()`. The constructor only creates
the `QApplication` and applies metadata. Everything that can fail happens in
`run()` so the process can return a meaningful exit code.

The implemented order is:

1. `main()` constructs `Application`.
   - `QApplication` is created.
   - Application name, display name, and version are set from
     `ApplicationMetadata`.
   - No logging, window, or service is created yet.
2. `Application::run()` verifies it has not already run.
3. `ApplicationLifecycle::beginInitialization()` moves
   `Uninitialized -> Initializing`.
4. **Runtime environment** (required):
   - `ApplicationPaths` resolves the data, configuration, cache, and log
     locations through `QStandardPaths`.
   - The log directory is created. This is the only directory needed
     immediately.
   - Failure is returned as a `FileWriteFailed` or `ResourceUnavailable` error.
5. **Logging** (required; file output is optional):
   - `Logger::initialize` starts console logging and attempts file logging.
   - The Qt message handler is installed so Qt diagnostics reach the same log.
   - Version, build configuration, commit, Qt runtime, and runtime paths are
     logged.
   - If the file cannot be opened, a warning is logged and console logging
     continues. This is the one optional failure in the current startup.
6. **Error handling integration**:
   - No separate initialization exists or is needed. `Error` and `Result` are
     value types, and `report()` uses the logger when it is available.
   - Before the logger is initialized, `report()` falls back to `stderr`.
   - Startup logs that the integration is ready.
7. **Configuration** (required):
   - `Application` creates and owns the `ConfigurationService` infrastructure
     adapter, which implements the Qt-free `application::ApplicationSettingsGateway`,
     and loads the INI-backed application settings. Initialization failures stop
     startup with a structured error. The service and its settings are documented
     in [Application configuration](APPLICATION_CONFIGURATION.md).
8. **Application services** (required):
   - `Application` parses the compiled application version and creates the
     single `ApplicationServices` aggregate with a real `FfprobeBackend`.
   - The aggregate owns `ProjectSession`, `ProbeService`, `MediaImportService`,
     and `TimelineService` in dependency order. Startup does not automatically
     create or open a project.
   - Version parsing or construction failures stop startup with a structured
     error. See [Application services](APPLICATION_SERVICES.md).
9. **Commands** (required):
   - `Application` creates and owns the single `CommandRegistry`.
   - `registerApplicationCommands()` registers the real application commands
     (`application.settings.open` and `application.exit`) against the
     `ApplicationCommandHost` implemented by `Application`.
   - Registration failures (duplicate IDs, invalid definitions, shortcut
     conflicts) fail the step with a structured command error.
10. **Main window** (required):
    - `ui::MainWindow` is created with the command registry and the
      `Application` command context, and is owned by `std::unique_ptr`.
    - The application layer adds the real application commands to the File menu
      as registry-backed `CommandAction` objects.
    - It is not shown yet.
11. **Shutdown handlers**:
    - `QCoreApplication::aboutToQuit` is connected to a handler that logs the
      event and requests shutdown.
12. `ApplicationLifecycle::markReady()` moves `Initializing -> Ready`.
13. `ApplicationLifecycle::markRunning()` moves `Ready -> Running`.
14. The main window is shown.
15. `QApplication::exec()` starts the Qt event loop exactly once.

No startup step is invented for a subsystem that does not exist. Real
project-session, probing, media-import, and sequence-level timeline services
are now initialized by the application services stage; audio/effects services
and media decoding do not exist yet, and the basic clip edit/undo services have
no startup initialization or UI commands yet, so they are absent from the
sequence. They are added when they have real initialization work.

## 5. Initialization ownership

`Application` owns the lifecycle and decides which steps exist and in what
order. `ApplicationLifecycle` owns the mechanics:

- it validates the current state before each step;
- it runs the step's startup action;
- on success, it records the step name and optional cleanup action;
- on failure, it records the first error and moves to `Failed`.

The step list is explicit code in `Application::startUp()`:

```cpp
const auto runtime = lifecycle_.initialize(
    "runtime environment", [this]() {
        return initializeRuntimeEnvironment();
    });

const auto logging = lifecycle_.initialize(
    "logging", [this]() { return initializeLogging(); },
    [this]() { shutdownLogging(); });
```

This is intentionally not a dependency graph or a service registry. The order
is readable in one function. A future module is inserted at the correct point
with one more `initialize(...)` call.

Rules for new steps:

- A step is required unless there is a deliberate reason to continue after it
  fails.
- A required step returns a failure and stops startup.
- An optional step logs a warning and returns success.
- A step that allocates a resource supplies a cleanup action.
- A step that only computes paths or metadata may omit cleanup.
- Cleanup actions must not throw. If one does, the lifecycle catches it,
  reports it, and continues with the remaining cleanup actions.

## 6. Startup failure behavior

When a startup action fails:

1. The error is preserved with its code, category, severity, module, detail, and
   source location.
2. `ApplicationLifecycle` appends the context
   `during startup step '<name>'` and records the first failure.
3. The state becomes `Failed`.
4. `Application::startUp()` stops immediately. No later step runs.
5. `Application::reportStartupFailure()` reports the error exactly once with the
   log-only context `application startup failed`.
6. A critical log line records that startup is aborting.
7. `completeShutdown()` runs cleanup for the steps that succeeded, in reverse
   order. The failing step has no recorded cleanup, so a partially initialized
   component is never touched.
8. The main window is never shown.
9. `run()` returns `ApplicationExitCode::StartupFailure` (1).

If the failure happens before logging is initialized, `report()` writes the
formatted error to `stderr`. Diagnostics are not lost.

The error's `ErrorSeverity` describes the failure itself; the startup boundary
decides the consequence. Any failed required step is fatal to startup, even when
the underlying error is marked `Recoverable`.

The application does not continue with a partially initialized state, and it
does not attempt to repair a component that failed to initialize.

## 7. Shutdown sequence

The normal shutdown path is:

1. The user closes the last window. Qt's default `quitOnLastWindowClosed`
   behavior ends the event loop.
2. `QCoreApplication::aboutToQuit` fires. The handler logs the event and calls
   `requestShutdown()`, moving `Running -> ShuttingDown`.
3. `exec()` returns.
4. `run()` logs the event-loop exit code.
5. `requestShutdown()` is called again; it is a no-op because the state is
   already `ShuttingDown`.
6. `completeShutdown()` runs recorded cleanup actions in reverse
   initialization order:
   - the main window is released, destroying its registry-backed actions;
   - the command registry is shut down and released;
   - application services are reset in reverse composition order:
     `TimelineService` and `MediaImportService` are released, then
     `ProbeService` stops accepting work, cancels and joins its workers, and
     finally `ProjectSession` is released;
   - configuration is saved and released;
   - logging is shut down last (Qt handler removed, shutdown logged, file
     flushed and closed).
7. The state becomes `Stopped`.
8. `run()` returns `Success` (0), `ShutdownFailure` (3) if a cleanup action
   failed, or `UnexpectedFailure` (2) if the event loop returned a nonzero code.

`Application::~Application()` calls `completeShutdown()` again as a safety net.
Because the operation is idempotent, cleanup never runs twice.

### Background workers

`ProbeService`, owned by `ApplicationServices`, is the current background
worker pool. It participates in shutdown as follows:

- The owning component stops accepting new work when shutdown is requested.
- It signals cancellation through its own supported mechanism.
- It waits for its workers with a defined timeout policy. The timeout and the
  response to expiry must be documented by that component.
- It joins threads before releasing data the threads use.
- It never uses forced thread termination.
- Its cleanup action is registered with the lifecycle, so it runs before the
  resources it depends on are released.

The lifecycle itself does not know about threads and does not impose a wait
policy. That policy belongs to the component that owns the workers.

## 8. Resource cleanup

Ownership rules:

- Prefer automatic storage for simple values.
- Use `std::unique_ptr` for dynamic single ownership. The configuration
  service, application services aggregate, command registry, and main window
  are the current examples. A `SettingsDialog` owns its `SettingsDraft` for one
  modal invocation and borrows the gateway; the configuration service outlives
  the dialog because it is owned by `Application`.
- Follow Qt parent-child ownership inside widgets. `MainWindow` parents its
  central widget, layout, label, and added `CommandAction` objects to the
  window. The registry must outlive the actions that read it; the main window
  cleanup step runs before the command registry cleanup step.
- Do not use manual `new`/`delete` outside Qt's ownership model.
- Do not add a custom memory manager.

Cleanup rules:

- Cleanup actions are registered only after a startup action succeeds.
- Cleanup runs in reverse initialization order.
- Cleanup runs exactly once, guarded by `cleanupComplete_`.
- Cleanup is best-effort. A throwing action is converted to an `Error`,
  reported, and does not stop the remaining actions.
- The lifecycle's destructor calls `completeShutdown()` as a final safety net.
- The logger is shut down last because it was initialized early. This keeps
  logging available while components are released.

## 9. Qt integration

- `Application` derives from `QApplication` and privately implements
  `ApplicationCommandHost` for the real command callbacks.
- The existing `ui::MainWindow` derives from `QMainWindow`. It remains the only
  top-level window. It receives the registry and active command context and
  owns the resulting `CommandAction` objects through Qt parenting. Actions read
  metadata, shortcuts, availability, and check state from the registry and
  dispatch through `CommandRegistry::execute()`; the window implements no
  command behavior. See [Command system](COMMAND_SYSTEM.md).
- Window close requests use normal Qt mechanisms. There is no custom close
  event and no manual event loop.
- `QApplication::exec()` is called exactly once. `run()` rejects a second call.
- `QCoreApplication::aboutToQuit` is the shutdown notification.
- `Application::notify()` is the last-resort boundary for exceptions thrown by
  event handlers. It converts and reports them and returns `false`; it does not
  attempt to repair corrupted state.
- `QApplication::exit()` is not called from background threads. Probe worker
  callbacks receive and produce value data only; future code must return
  results to the owning thread, request shutdown through the owning component,
  and let the application layer decide when to leave the event loop.
- Qt automation (`AUTOMOC`, `AUTOUIC`, `AUTORCC`) is scoped to the Qt targets.
  `keymist_lifecycle` and its tests do not link Qt.

## 10. Runtime directories

`ApplicationPaths` uses `QStandardPaths`, which follows platform conventions:

| Path | Qt location | Windows | Linux |
| --- | --- | --- | --- |
| Data | `AppLocalDataLocation` | `%LOCALAPPDATA%\Keymist` | `~/.local/share/Keymist` |
| Configuration | `AppConfigLocation` | `%LOCALAPPDATA%\Keymist` | `~/.config/Keymist` |
| Cache | `CacheLocation` | `%LOCALAPPDATA%\Keymist\cache` | `~/.cache/Keymist` |
| Logs | Data directory + `logs` | `%LOCALAPPDATA%\Keymist\logs` | `~/.local/share/Keymist/logs` |

Notes:

- On Windows, `AppConfigLocation` currently resolves to the same directory as
  `AppLocalDataLocation`. The paths are still kept as separate fields so future
  configuration handling can change independently.
- No organization name is set yet, so Qt derives these directories from the
  application name. When an organization is defined, set it once in
  `ApplicationMetadata` and the paths follow.
- The log directory is created during startup because logging needs it
  immediately. Data, configuration, and cache directories are resolved but not
  created until a component needs them.
- Runtime data is never written into the source tree or the installation
  directory.
- If the log directory cannot be created, startup fails with a structured
  `FileWriteFailed` error. The error includes the path and the operating-system
  message in `detail()`.

## 11. Exit code policy

`ApplicationExitCode` is separate from the internal `ErrorCode` values.

| Code | Name | Meaning |
| ---: | --- | --- |
| 0 | `Success` | Startup succeeded, the event loop ended normally, and cleanup completed. |
| 1 | `StartupFailure` | A required startup step failed. The application never became `Ready`. |
| 2 | `UnexpectedFailure` | An exception reached `main()`, or the Qt event loop requested a nonzero exit code. |
| 3 | `ShutdownFailure` | The event loop ended normally, but at least one cleanup action failed. |

The set is intentionally small. Internal error codes identify what failed;
process exit codes tell scripts and packaging tools how the process ended.

## 12. Logging and Error Handling integration

Logging:

- The logger is initialized immediately after the runtime environment, before
  the window or any component that logs.
- Startup logs the version, build configuration, optional commit, Qt runtime,
  and runtime paths.
- Each successful stage is logged, and shutdown progress is logged while the
  logger is still available.
- File logging is optional. If it fails, console logging continues and a
  warning is emitted. This is an explicit optional-service policy, not a silent
  failure.
- Logging is shut down last, after the window and other components are released.

Error handling:

- Startup actions return `Result<void>` instead of throwing for expected
  failures.
- The first failure is preserved in `ApplicationLifecycle::failure()`.
- The lifecycle adds the failing step as context and does not log. `Application`
  reports the error once, at the layer that decides startup cannot continue.
- Cleanup exceptions are converted with `fromException`, reported once per
  action, and do not stop later cleanup.
- `Application::notify()` converts exceptions from Qt event handlers.
- `main()` catches anything that escapes the application and returns
  `UnexpectedFailure`.
- Before the logger exists, `report()` writes to `stderr`. There is no second
  logging system and no recursion into the logger.

## 13. How future modules participate

When a module gains real initialization work, add it to the sequence instead of
creating a global singleton:

```cpp
const auto project = lifecycle_.initialize(
    "project service",
    [this]() { return projectService_.initialize(paths_.dataDirectory); },
    [this]() { projectService_.shutdown(); });

if (!project)
{
    reportStartupFailure(project.error());
    return false;
}
```

Guidelines:

1. Insert the step after the components it depends on. Logging is always early;
   the window is last.
2. Return a structured `Error` with the module name and enough detail to
   diagnose the failure. Add context at module boundaries.
3. Do not log while propagating an error. The application layer reports the
   failure once.
4. Supply a cleanup action for every resource the step acquires.
5. Mark the step required unless the application can genuinely continue without
   it. Optional steps log a warning and return success.
6. Register background workers through their owner's cleanup action. Stop new
   work, cancel, join with a documented timeout, then release resources.
7. Do not create a service locator or a second lifecycle. Pass dependencies
   explicitly through constructors or small interfaces.
8. Add tests for the new step's success, failure, and cleanup behavior. The
   lifecycle tests show how to do this without Qt.
9. Update this document,
   [Project structure](PROJECT_STRUCTURE.md), and (when the component is
   exposed through user-invokable actions) [Command system](COMMAND_SYSTEM.md)
   when the startup order or dependency direction changes.

The goal is a startup sequence that a new contributor can read top to bottom and
a shutdown sequence that releases resources in the exact reverse order.
