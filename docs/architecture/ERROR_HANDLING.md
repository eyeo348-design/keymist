# Error handling

Keymist uses a single, centralized error-handling system in `keymist_core`. It
represents failures consistently, carries them across module boundaries, and
reports them through the existing logging system. The system is independent of
Qt and the user interface.

This document describes the implemented design. For the surrounding module
boundaries, see [Architecture overview](overview.md) and
[Project structure](PROJECT_STRUCTURE.md). For the logger used to report
errors, see [Logging system](LOGGING_SYSTEM.md).

## 1. Architecture

The error system lives in `src/core` under the namespace
`keymist::core::errors`:

| Component | Location | Responsibility |
| --- | --- | --- |
| `ErrorCode` | `include/keymist/core/errors/ErrorCode.h` | Stable, portable error identity. |
| `ErrorCategory` | `include/keymist/core/errors/ErrorCategory.h` | Broad classification of the originating area. |
| `Error` | `include/keymist/core/errors/Error.h`, `src/errors/Error.cpp` | One failure: code, category, severity, message, optional detail, module, context, and source location. |
| `Result` | `include/keymist/core/errors/Result.h` | A value-or-error container for operations that may fail. |
| `ErrorHandler` | `include/keymist/core/errors/ErrorHandler.h`, `src/errors/ErrorHandler.cpp` | Reports errors through the logger, converts exceptions, and provides the boundary helpers. |

The design keeps two concerns separate:

- **Representing and propagating** a failure is cheap, silent, and does not
  require the logger.
- **Reporting** a failure is an explicit action taken once by the layer that
  handles it.

That separation is what prevents duplicate log entries while an error travels
up through several modules.

Dependency direction:

```text
modules -> keymist::core::errors -> keymist::core::logging -> standard library
```

The error system does not depend on Qt. The application and UI layers may use it
and may translate technical details into user-facing text.

## 2. Error representation

`Error` is a small value type. It is copyable, movable, and cheap to pass by
value or const reference. It stores:

| Field | Required | Meaning |
| --- | --- | --- |
| `code` | yes | Stable `ErrorCode` identity. |
| `category` | yes | `ErrorCategory` classification. |
| `severity` | yes | `ErrorSeverity` describing how the caller should react. |
| `message` | yes | Short technical summary, for logs and diagnostics. |
| `detail` | no | Longer explanation, often with platform or third-party information. |
| `module` | no | Name of the module that first produced the error. |
| `context` | no | Accumulated notes added as the error crossed boundaries. |
| `location` | yes | `std::source_location` captured where the error was created. |

Accessors return `std::string_view` for the text fields. The views are valid for
as long as the `Error` is alive. `location()` returns the stored
`std::source_location` by const reference.

The optional fields are represented by empty strings, so there is no separate
"is present" flag per field. `hasDetail()`, `hasModule()`, and `hasContext()`
express intent at the call site.

### Creating errors

Use the `makeError` factories. They capture the call site automatically:

```cpp
using namespace keymist::core::errors;

// Category and severity inferred from the code.
auto error = makeError(ErrorCode::FileNotFound, "Project file is missing");

// Explicit category, severity inferred from the code.
auto invalid = makeError(ErrorCode::InvalidProject, ErrorCategory::Project,
                         "Project file is not valid");

// Explicit category and severity.
auto fatal = makeError(ErrorCode::InternalFailure, ErrorCategory::Internal,
                       ErrorSeverity::Internal, "Invariant broken");
```

`defaultCategoryFor(code)` and `defaultSeverityFor(code)` document and provide
the inferred values. Callers override them only when the surrounding module has
better information.

### Annotating errors

Annotations return copies, so a shared `Error` is never mutated:

```cpp
auto error = makeError(ErrorCode::FileAccessDenied, "Cannot read media")
                 .withModule("media")
                 .withDetail("The operating system returned access denied")
                 .withContext("while opening clip 3");
```

- `withDetail` replaces the detail text.
- `withModule` sets the module only if none is set. The first producer knows
  where the root cause lives, so later layers cannot overwrite it.
- `withContext` appends an entry. Multiple entries are separated by `"; "`.

`format()` renders a technical one-line form such as:

```text
[FileSystem/FileAccessDenied] severity=Recoverable Cannot read media | detail: The operating system returned access denied | module: media | context: while opening clip 3 | at src/media/MediaSource.cpp:42 in load
```

This text is for logs and diagnostics, not for end users.

## 3. Error categories

Categories group failures for routing and presentation. They are a single enum,
not separate implementations.

| Category | Meaning |
| --- | --- |
| `General` | Uncategorized or shared failure. |
| `Core` | Foundations: invalid arguments, cancellation, unavailable resources, core utilities. |
| `FileSystem` | Files, directories, streams, permissions. |
| `Project` | Project model, loading, saving, validation. |
| `Media` | Media probing, decoding, encoding, format support. |
| `Audio` | Audio decoding, mixing, routing, playback. |
| `Timeline` | Timeline model and editing. |
| `Effects` | Effect definitions and processing. |
| `UI` | User-interface and presentation failures. |
| `Configuration` | Application settings and configuration loading. |
| `Command` | Command registration, lookup, validation, shortcuts, and execution. |
| `Internal` | Broken invariants and unexpected internal failures. |

The set is deliberately small. Add a category only when a module starts
producing errors of its own, and document the new meaning here. Do not create a
category per class or per feature.

## 4. Error codes

Error codes are stable, portable, application-level identities. They are not
operating-system error numbers. Platform or third-party details belong in
`detail()`, so programmatic checks stay portable.

Numeric values are part of the public contract. Never renumber an existing code.
New codes go into the reserved block for their module:

| Block | Owner |
| --- | --- |
| `0-99` | General and core |
| `100-199` | File system |
| `200-299` | Project |
| `300-399` | Media |
| `400-499` | Commands |
| later | Audio, timeline, and effects receive their own blocks |

Current codes:

| Code | Value | Default category | Default severity |
| --- | --- | --- | --- |
| `GeneralUnknown` | 0 | `General` | `Unrecoverable` |
| `InvalidArgument` | 1 | `General` | `Recoverable` |
| `OperationCancelled` | 2 | `General` | `Cancelled` |
| `ResourceUnavailable` | 3 | `General` | `Recoverable` |
| `InternalFailure` | 10 | `Internal` | `Internal` |
| `FileNotFound` | 100 | `FileSystem` | `Recoverable` |
| `FileAccessDenied` | 101 | `FileSystem` | `Recoverable` |
| `FileReadFailed` | 102 | `FileSystem` | `Recoverable` |
| `FileWriteFailed` | 103 | `FileSystem` | `Recoverable` |
| `InvalidProject` | 200 | `Project` | `Recoverable` |
| `UnsupportedMediaFormat` | 300 | `Media` | `Recoverable` |
| `CommandNotFound` | 400 | `Command` | `Recoverable` |
| `CommandAlreadyRegistered` | 401 | `Command` | `Recoverable` |
| `CommandInvalidContext` | 402 | `Command` | `Recoverable` |
| `CommandUnavailable` | 403 | `Command` | `Recoverable` |
| `CommandShortcutConflict` | 404 | `Command` | `Recoverable` |
| `CommandRegistryClosed` | 405 | `Command` | `Recoverable` |

`toString(ErrorCode)` and `toString(ErrorCategory)` return stable diagnostic
names. `isKnownErrorCode` and `isKnownErrorCategory` validate values that came
from external input or serialized data.

Do not add a code "just in case". Add one when a caller needs to distinguish a
failure programmatically or when a module needs to report it consistently.

## 5. Result API

`Result<T, E = Error>` holds either a value or an error. `Result<void, E>` is the
specialization for operations without a return value. Both are in
`Result.h`.

```cpp
Result<Project> loadProject(const Path &path);

auto result = loadProject(projectPath);

if (!result)
{
    // Handle the error. The original code and category are preserved.
    report(result.error());
    return;
}

Project project = std::move(result).value();
```

### Inspecting

| Member | Meaning |
| --- | --- |
| `hasValue()` / `hasError()` | Explicit state checks. |
| `operator bool` | `true` on success; use `if (!result)`. |
| `value()` | The value. Throws `BadResultAccess` if the result is an error. |
| `error()` | The error. Throws `BadResultAccess` if the result is a success. |
| `valueOr(fallback)` | The value, or a fallback when the result is an error. |

`BadResultAccess` is a `std::logic_error` and signals a programming mistake, not
an operational failure. It exists so a bug is caught immediately in tests and
Debug builds instead of reading invalid memory. Do not catch it to implement
normal control flow.

### Constructing

```cpp
Result<int> success = 42;                       // implicit value
Result<int> failure = makeError(ErrorCode::FileNotFound, "missing");

auto a = Result<int>::success(42);              // explicit form
auto b = Result<int>::failure(makeError(ErrorCode::FileNotFound, "missing"));

Result<void> ok;                                // void success
Result<void> bad = makeError(ErrorCode::InvalidArgument, "bad");
```

Values may be move-only:

```cpp
Result<std::unique_ptr<Project>> result = std::make_unique<Project>();
auto project = std::move(result).value();
```

`Result` is a small wrapper around `std::variant` (and `std::optional` for
`void`). It does not add a dependency and does not implement a monadic
framework.

## 6. Error propagation

Errors travel upward through `Result`. The rules are:

1. **Preserve the root cause.** Keep the original code, category, severity,
   module, and location. Do not replace a specific error with `GeneralUnknown`.
2. **Add context at boundaries.** When a module cannot handle an error, append
   `withContext(...)` before returning it.
3. **Do not log while propagating.** Only the layer that handles the error calls
   `report()`.
4. **Do not use exceptions for expected failures.** Return a `Result`.

Example: media loading fails because the file cannot be accessed.

```cpp
// media module
Result<MediaSource> openMedia(const Path &path)
{
    std::error_code ec;
    if (!std::filesystem::exists(path, ec))
    {
        return makeError(ErrorCode::FileNotFound, "Media file does not exist")
            .withModule("media")
            .withDetail(path.string());
    }

    // ...
}
```

```cpp
// project module
Result<Project> loadProject(const Path &path)
{
    auto media = openMedia(mediaPath);
    if (!media)
    {
        // Keep the FileSystem/FileNotFound root cause and explain where it
        // happened in the project workflow.
        return Result<Project>::failure(
            media.error().withContext("while loading project media"));
    }

    // ...
}
```

The project layer can inspect `error().code() == ErrorCode::FileNotFound` if it
wants to offer relinking. The message is never used for control flow.

## 7. Exceptions policy

Use `Result` for expected operational failures:

- missing files and directories;
- invalid project data;
- unsupported media formats;
- failed resource loading;
- user cancellation;
- invalid arguments.

Use exceptions only where they are genuinely appropriate:

- unexpected exceptional conditions;
- third-party APIs that throw;
- constructor or initialization failures where a `Result` cannot reasonably be
  returned;
- programming errors such as invalid `Result` access.

Boundary rules:

- Do not catch every exception and silently ignore it.
- Catch at the application boundary, the Qt event boundary, and any future
  worker-thread entry point.
- Convert third-party exceptions with `fromException(...)` and preserve
  `what()` in the message.
- Never let an exception escape across a thread entry point or through the Qt
  event loop.
- Do not use exceptions to signal ordinary failure that the caller is expected
  to handle.

`fromException` produces an `InternalFailure` / `Internal` / `Internal` error.
A `std::exception` keeps its `what()` text; any other exception becomes
`"Unknown exception"`.

## 8. Logging integration

The error system reports through the existing logger. It does not create a
second logging mechanism.

`ErrorHandler.h` provides:

| Function | Purpose |
| --- | --- |
| `logLevelFor(ErrorSeverity)` | Maps severity to a logger level. |
| `report(const Error &)` | Logs the error once, with code, category, detail, module, context, and origin. |
| `report(const Error &, std::string_view)` | Logs the error with an extra context entry for the log only. |
| `fromException(...)` | Converts an exception into an `Error` without logging. |
| `reportCurrentException(...)` | Converts and reports the current exception, returning the `Error`. |

Severity mapping:

| Error severity | Log level |
| --- | --- |
| `Recoverable` | `Warn` |
| `Unrecoverable` | `Error` |
| `Cancelled` | `Info` |
| `Internal` | `Critical` |

Rules:

- **Creating an `Error` never logs.** An error can be inspected, propagated, or
  handled without producing output.
- **The handling layer reports once.** If a function returns an error to its
  caller, it does not report it. The caller that decides the outcome reports it.
- **Context is preserved.** `report` passes the error's original source location
  to the logger, so the log line points at the root cause, not at the reporting
  call.
- **Failures do not recurse.** If the logger is unavailable or formatting fails,
  `report` writes a fixed diagnostic to `stderr` and returns. It never throws.
- **Cancellation is not an error.** It is reported at `Info` when the handling
  layer chooses to log it.

The logger uses the category `"error"` for these records.

## 9. Recoverable and unrecoverable errors

`ErrorSeverity` tells the caller how to react. It is independent of the code,
so the same code can be treated differently in different workflows.

| Severity | Meaning | Typical response |
| --- | --- | --- |
| `Recoverable` | Expected failure; the operation can be skipped or retried. | Offer relinking, skip the item, continue. |
| `Unrecoverable` | The operation cannot complete. | Report the failure and reject the operation. |
| `Cancelled` | The user or a policy stopped the operation. | Stop quietly; log at `Info` if useful. |
| `Internal` | A broken invariant or unexpected failure. | Preserve diagnostics; let the boundary decide whether to shut down. |

Examples:

- Missing media is `Recoverable` / `FileNotFound`: allow relinking or skipping.
- An invalid project file is `Recoverable` / `InvalidProject`: report the problem
  and reject loading.
- A failed thumbnail is `Recoverable`: keep the rest of the application running.
- A broken invariant is `Internal`: report diagnostics and let the application
  boundary initiate a controlled shutdown if continuing is unsafe.

The error system never terminates the application on its own. It provides the
information; the boundary decides.

## 10. Application-level error boundaries

Keymist has four boundaries today:

1. **`main()`** wraps application construction and `run()` in `try`/`catch`.
   A `std::exception` is converted with `fromException`, reported, and followed
   by a short `stderr` message and `ApplicationExitCode::UnexpectedFailure`.
   An unknown exception is handled the same way.
2. **`Application::notify`** wraps Qt event delivery. Qt does not support
   exceptions crossing its event loop, so an exception thrown by an event
   handler is converted, reported, and contained by returning `false`.
3. **`Application` and `ApplicationLifecycle`** handle expected startup
   failures. Startup actions return `Result<void>`; the first failure is
   recorded, reported once, and followed by reverse-order cleanup. The process
   exits with `ApplicationExitCode::StartupFailure` and the main window is never
   shown.
4. **`CommandRegistry`** contains exceptions from availability providers and
   command handlers, converting them into `InternalFailure` errors with module
   `commands` and execution context. Expected handler failures remain `Result`
   values with their original code/category preserved. The Qt `CommandAction`
   adapter reports a failed execution once at the user interaction boundary and
   never turns it into success. See [Command system](COMMAND_SYSTEM.md).

These boundaries are last resorts. They log diagnostics and fail the current
operation; they do not pretend the operation succeeded and they do not attempt
to repair corrupted state. Normal operational failures never reach them because
they are represented by `Result`.

The startup order, state transitions, cleanup rules, and complete exit-code
policy are described in [Application lifecycle](APPLICATION_LIFECYCLE.md).

Future worker threads must use the same pattern: catch at the thread entry
point, convert with `fromException`, report, and return a failure to the owner.

## 11. Future UI integration

Core provides technical information only. The UI layer will translate it into
readable, localized text.

Recommended split:

- **Core** exposes `code()`, `category()`, `severity()`, `message()`,
  `detail()`, `module()`, `context()`, and `location()`. It contains no dialog
  text and no language-specific strings.
- **UI** maps `ErrorCode` and `ErrorCategory` to localized messages, optionally
  showing `detail()` behind a "Show details" control.
- **Application** decides which errors are shown, which are only logged, and
  which offer recovery actions such as relinking or retrying.

A future error dialog service should accept an `Error` and a small presentation
policy (title, recovery actions, whether details are expandable). Do not add
that service to core, and do not hardcode English or Arabic dialog text in core.

`message()` is a technical fallback for logs and developer diagnostics. It is
not a substitute for a localized user message.

## 12. Usage examples

### Returning a value or an error

```cpp
Result<MediaInfo> probe(const Path &path)
{
    std::error_code ec;
    if (!std::filesystem::exists(path, ec))
    {
        return makeError(ErrorCode::FileNotFound, "Media file does not exist")
            .withModule("media")
            .withDetail(path.string());
    }

    if (!isSupported(path))
    {
        return makeError(ErrorCode::UnsupportedMediaFormat,
                         "Unsupported media format")
            .withModule("media")
            .withDetail(path.extension().string());
    }

    return MediaInfo{/* ... */};
}
```

### Returning success or failure without a value

```cpp
Result<void> saveProject(const Project &project, const Path &path)
{
    std::ofstream stream(path, std::ios::binary);

    if (!stream)
    {
        return makeError(ErrorCode::FileWriteFailed,
                         "Cannot open the project file for writing")
            .withModule("project")
            .withDetail(path.string());
    }

    // ...
    return {};
}
```

### Adding context while propagating

```cpp
auto result = saveProject(project, path);
if (!result)
{
    return Result<void>::failure(
        result.error().withContext("while saving the current project"));
}
```

### Reporting once at the handling layer

```cpp
void openProjectFromMenu(const Path &path)
{
    auto result = loadProject(path);

    if (!result)
    {
        report(result.error());
        showProjectError(result.error()); // future UI translation
        return;
    }

    applyProject(std::move(result).value());
}
```

### Converting an exception at a boundary

```cpp
try
{
    thirdPartyCall();
}
catch (...)
{
    const auto error = reportCurrentException("while importing media");
    return Result<void>::failure(error);
}
```

## 13. Common mistakes to avoid

- **Logging at every layer.** Report once, at the layer that handles the error.
  Propagate silently everywhere else.
- **Replacing the root cause.** Do not convert a specific error into
  `GeneralUnknown` just because a higher layer does not recognize it. Add
  context and preserve the code.
- **Using messages for control flow.** Check `code()`, not `message()` text.
- **Using exceptions for expected failures.** Missing files, invalid projects,
  and cancellation are `Result` cases.
- **Ignoring a `Result`.** Inspect it with `if (!result)` or `hasValue()`.
  `Result` is marked `[[nodiscard]]` to help.
- **Accessing the wrong state.** `value()` on an error or `error()` on a success
  throws `BadResultAccess`. Check first.
- **Putting UI text in core.** Core messages are technical and unlocalized. The
  UI owns user-facing text.
- **Catching and swallowing exceptions.** Convert, report, and return a failure.
- **Assuming `Error` keeps caller strings alive.** `Error` owns its text, but the
  `std::string_view` accessors are only valid while the `Error` is alive.
- **Adding speculative codes or categories.** Add them when a module needs
  them, and document the meaning.
- **Terminating on ordinary errors.** Let the caller decide. Only the
  application boundary handles truly unexpected failures.
