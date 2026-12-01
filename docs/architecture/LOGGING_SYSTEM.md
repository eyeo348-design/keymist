# Logging system

The Keymist logging system is a small, centralized, thread-safe logger that
lives in the `keymist_core` library. It writes formatted records to the console
and to a rotating file, and it has no dependency on Qt or the user interface.
The application owns the logger's lifetime and configuration; every other module
only calls the logging macros.

This document describes the implemented design. For the surrounding module
boundaries, see [Architecture overview](overview.md) and
[Project structure](PROJECT_STRUCTURE.md). For how failures are represented and
propagated before they are logged, see [Error handling](ERROR_HANDLING.md).

## 1. Goals and constraints

- **One process-wide logger.** All modules write through the same instance so
  output is ordered, consistently formatted, and easy to redirect.
- **Core ownership.** The logger lives in `src/core` and depends only on the C++
  standard library. Qt is optional and never enters core.
- **Synchronous and thread-safe.** A call formats and writes the record before it
  returns. Concurrent callers are serialized; there is no background logging
  thread.
- **Never throw through the logging API.** Every public entry point is `noexcept`
  and swallows internal failures. A broken log sink must not crash the
  application.
- **Type-safe formatting without `std::format`.** A minimal `{}` formatter keeps
  the code portable across the supported MSVC, GCC, and Clang toolchains, which
  do not all ship `<format>`.
- **No heavyweight dependency.** The implementation is a few hundred lines of
  standard C++.

## 2. Components

| Component | Location | Responsibility |
| --- | --- | --- |
| `LogLevel` | `include/keymist/core/logging/LogLevel.h` | Severity enum, labels, comparison helpers. |
| `LogRecord` | `include/keymist/core/logging/LogRecord.h` | A single record: timestamp, level, message, category, source location, thread id. |
| `LogConfig` | `include/keymist/core/logging/LogConfig.h` | Runtime configuration and value sanitization. |
| `Logger` | `include/keymist/core/logging/Logger.h`, `src/logging/Logger.cpp` | Singleton facade, sinks, rotation, thread safety. |
| Formatter | `src/logging/LogFormatter.h`, `src/logging/LogFormatter.cpp` | Console and file line layout, timestamps, thread id, colors. |
| Qt adapter | `src/app/logging/QtLogAdapter.h`, `.cpp` | Optional bridge from Qt messages into the logger. |

The public headers are included as `"keymist/core/logging/..."`. The formatter
is private to `keymist_core`.

## 3. Severity levels

Levels are ordered from most verbose to most severe. A record is emitted when
its level is greater than or equal to the configured minimum.

| Level | Label | Typical use |
| --- | --- | --- |
| `Trace` | `TRACE` | Fine-grained diagnostics, usually disabled. |
| `Debug` | `DEBUG` | Development detail; default minimum in Debug builds. |
| `Info` | `INFO` | Normal lifecycle and state changes. |
| `Warn` | `WARN` | Unexpected but recoverable conditions. |
| `Error` | `ERROR` | A failed operation the user may notice. |
| `Critical` | `CRITICAL` | Severe failure or imminent shutdown. |

`LogLevel.h` also provides `toString(LogLevel)`, `isAtLeast(value, minimum)`,
`isValidLogLevel(level)`, and `kDefaultLogLevel` (`Info`).

## 4. Public API

The recommended entry point is the macro family. Each macro supplies the
caller's `std::source_location` automatically and checks the level *before*
evaluating its arguments, so a disabled message costs one atomic load and no
formatting.

```cpp
#include "keymist/core/logging/Logger.h"

KEYMIST_LOG_INFO("Opened project '{}' with {} tracks", name, trackCount);
KEYMIST_LOG_WARN("Retrying after error code {}", code);
KEYMIST_LOG_ERROR("Failed to load '{}': {}", path, reason);
```

Available macros: `KEYMIST_LOG_TRACE`, `KEYMIST_LOG_DEBUG`, `KEYMIST_LOG_INFO`,
`KEYMIST_LOG_WARN`, `KEYMIST_LOG_ERROR`, `KEYMIST_LOG_CRITICAL`.

The `Logger` class also exposes lower-level entry points for code that already
has source information:

- `initialize(const LogConfig&)` — apply configuration and open the file.
  Returns `false` when file logging could not start; console logging stays
  active and a diagnostic is written to `stderr`.
- `shutdown()` — flush and close the file. Console logging remains available.
  Safe to call more than once.
- `setMinimumLevel(LogLevel)` / `minimumLevel()` — change or read the threshold
  without reopening the file.
- `isEnabled(LogLevel)` — cheap level check used by the macros.
- `isInitialized()`, `isConsoleEnabled()`, `isFileEnabled()` — current state.
- `log(...)` overloads — formatted records, with or without a category, plus an
  overload taking explicit `file`, `function`, and `line` for adapters.
- `write(const LogRecord&)` — record-level entry point. The record's string
  views must stay valid for the duration of the call.

`Logger` is non-copyable and non-movable. Obtain it only through
`Logger::instance()`.

### Formatting rules

The formatter supports positional-free `{}` placeholders in order and the
escapes `{{` and `}}`:

```cpp
KEYMIST_LOG_INFO("literal {{braces}} and value {}", 42);
// -> literal {braces} and value 42
```

It prints integers, floating-point values, `bool`, `char`, C and C++ strings,
`const char[N]` literals, `nullptr`, non-character pointers (as `0x...`), and
`std::filesystem::path`. Extra arguments are appended as
`[extra arguments: ...]`, and a missing argument renders as
`<missing argument>`.

Format specifiers such as `{:03}` or `{:.2f}` are **not** supported. Format the
value first if you need width, precision, or padding.

## 5. Output format

**Console** (stdout for Trace/Debug/Info, stderr for Warn/Error/Critical):

```text
2026-12-01 06:23:06.727 [INFO] Keymist 0.1.0 starting (Application.cpp:92)
```

When colors are enabled and the terminal supports ANSI/VT sequences, the level
label is colorized. Otherwise output is plain text.

**File** (adds the thread id, full source path, and function):

```text
2026-12-01 06:23:06.727 [INFO] [tid=0x981b8e3048301988] Keymist 0.1.0 starting (D:\keymist v0.1\src\app\application\Application.cpp:92 in void __cdecl keymist::Application::initializeLogging(void))
```

Both use `YYYY-MM-DD HH:MM:SS.mmm` in local time. When a category is supplied,
it appears as `[category]` after the level. The Qt adapter uses the category
`qt`.

## 6. Configuration

`LogConfig` controls runtime behavior. Defaults are safe for a desktop
application:

| Field | Default | Meaning |
| --- | --- | --- |
| `minimumLevel` | `LogLevel::Info` | Records below this level are dropped. |
| `consoleEnabled` | `true` | Write to stdout/stderr. |
| `fileEnabled` | `true` | Write to the rotating file. |
| `colorsEnabled` | `true` | Colorize console output when the terminal supports it. |
| `maxFileSizeBytes` | 5 MiB | Rotate when the file would exceed this size. |
| `maxArchivedFiles` | 3 | Number of rotated archives to keep. |
| `logDirectory` | empty | Writable directory for the file. Required when `fileEnabled` is true. |
| `logFileName` | `keymist.log` | File name inside `logDirectory`. |

`LogConfig::sanitized()` returns a safe copy and is applied by
`Logger::initialize()`:

- An invalid `minimumLevel` resets to `Info`.
- `maxFileSizeBytes` below `kMinLogFileSizeBytes` (512) resets to the default.
- `maxArchivedFiles` above `kMaxArchivedLogFilesLimit` (100) is clamped.
- An empty `logFileName` becomes `keymist.log`.
- `logFileName` is reduced to a single path component, so a caller cannot escape
  the configured directory.

The core logger never guesses a directory and never writes into the source tree.
The application chooses a platform-appropriate location (see
[Application integration](#8-application-integration)).

## 7. File output and rotation

- The file is opened in append mode; a new process adds to an existing log.
- Before opening, if the file already exceeds `maxFileSizeBytes`, it is rotated
  immediately.
- While writing, a record that would push the file past the limit triggers a
  rotation first, then the record is written to the fresh file.
- Rotation renames `keymist.log` to `keymist.log.1`, shifting older archives up
  to `maxArchivedFiles`, and deletes the oldest. The stream is closed, the files
  are renamed, and the stream is reopened.
- `maxArchivedFiles == 0` means "delete the current file instead of archiving".
- Warn and above are flushed after each write so crash diagnostics survive;
  lower levels rely on the normal stream buffer and the flush in `shutdown()`.

If rotation or a write fails, the logger reports the problem to `stderr`,
disables file output, and keeps console output running. It never retries
forever and never throws.

## 8. Application integration

The composition root (`src/app/application/Application.cpp`) owns the logging
lifecycle through the application lifecycle:

1. `main()` constructs `Application` without touching the logger. Logging is a
   startup step in `run()`, so a failure can be reported and returned as an exit
   code.
2. The runtime environment resolves the per-user paths first and creates the log
   directory. The logger receives `ApplicationPaths::logsDirectory`, which is
   `QStandardPaths::AppLocalDataLocation` plus `/logs` (for example
   `%LOCALAPPDATA%\Keymist\logs` on Windows).
3. `initializeLogging()` configures the logger, installs the Qt message handler,
   and logs the application version, build configuration, optional commit, Qt
   runtime, and runtime paths. If file logging fails, a warning is logged and
   console logging remains active.
4. `run()` logs entry to and exit from the event loop.
5. Logging is registered as a lifecycle cleanup action. Because it initialized
   early, `completeShutdown()` releases it last: the Qt handler is uninstalled,
   the shutdown message is logged, and the file is flushed and closed. The action
   is idempotent and the lifecycle guarantees it runs once.

The full startup and shutdown order is documented in
[Application lifecycle](APPLICATION_LIFECYCLE.md).

Debug builds default to `Debug`; Release builds default to `Info`. The build
type and version come from `ApplicationMetadata`, which is compiled from CMake
values (`KEYMIST_BUILD_TYPE`, `KEYMIST_VERSION`, and optional
`KEYMIST_GIT_COMMIT`).

### Qt message forwarding

`src/app/logging/QtLogAdapter` is a separate, optional adapter that routes
`qDebug`, `qInfo`, `qWarning`, `qCritical`, and `qFatal` output through the
central logger. It lives in the application module, not in core, so core stays
Qt-free.

Mapping:

| Qt type | Log level |
| --- | --- |
| `QtDebugMsg` | `Debug` |
| `QtInfoMsg` | `Info` |
| `QtWarningMsg` | `Warn` |
| `QtCriticalMsg` | `Error` |
| `QtFatalMsg` | `Critical` |

The handler converts the message to UTF-8, uses the category `qt`, and passes
Qt's file/function/line through. A `thread_local` guard drops any message
emitted while the handler itself is running, which prevents recursion. The
previous Qt handler is restored on uninstall.

## 9. Thread safety

- `Logger::isEnabled` and the configured level use `std::atomic<LogLevel>` with
  relaxed ordering, so the macro's pre-check is lock-free.
- Console and file writes are serialized by a single `std::mutex`. A record is
  formatted and written atomically with respect to other records, so lines never
  interleave.
- Message formatting uses a `thread_local` buffer, so argument formatting does
  not allocate a new string per call and does not contend across threads.
- Configuration changes (`initialize`, `setMinimumLevel`, `shutdown`) take the
  same mutex, so they cannot race an in-flight write.
- There is intentionally no background thread. Logging is synchronous: when the
  call returns, the record has been handed to the sinks.

## 10. Error handling

Logging must never crash the application. The guarantees are:

- Every public entry point is `noexcept`; internal exceptions are caught and
  reported with a fixed `stderr` diagnostic that bypasses the logger, so a
  failure cannot recurse.
- A missing or unwritable directory, a failed open, a failed rename, a failed
  write, or a failed flush disables file output and reports to `stderr`. Console
  output continues.
- `initialize()` returns `false` when file logging cannot start; callers may
  surface a warning but should not treat it as fatal.
- `shutdown()` ignores failures and is safe to call repeatedly.

## 11. Testing

`tests/core/logging/logging_test.cpp` is part of the `keymist_core_tests`
executable. GoogleTest discovery registers each `TEST` and `TEST_F` as its own
CTest entry under the `LoggingTests`, `LogLevelTests`, and `LogConfigTests`
suites. The tests use temporary directories and cover:

- level filtering and severity labels;
- formatting, escapes, missing and extra arguments;
- timestamps and source location;
- concurrency (multiple threads writing without interleaved or lost lines);
- file creation in nested directories and file-disabled mode;
- rotation and archive limits;
- invalid directories with console fallback;
- runtime configuration changes;
- log file name sanitization.

The test target links only `keymist_core`, so it runs without Qt. Run the
logging suite with:

```powershell
ctest --preset windows-msvc-debug -R LoggingTests --output-on-failure
```

See [Unit testing](../development/UNIT_TESTING.md) for the full test
infrastructure.

## 12. Practices and troubleshooting

**Use the macros, not `std::cout` or `qDebug`, for application diagnostics.**
Console output and Qt messages are forwarded through the logger so everything
lands in one file with one format.

**Choose the level deliberately.** `Debug` for development detail, `Info` for
lifecycle events, `Warn`/`Error` for recoverable failures, `Critical` for severe
problems. Avoid logging in tight loops at `Info` or above.

**Keep messages stable and searchable.** Start with a short, distinctive phrase;
put variable data in placeholders rather than concatenating strings.

**Do not log secrets or large buffers.** The file persists across runs.

Common issues:

| Symptom | Cause | Solution |
| --- | --- | --- |
| No file appears | `logDirectory` empty or unwritable, or `fileEnabled` false | Set a writable directory; check `isFileEnabled()` and the `stderr` diagnostic. |
| `initialize()` returns false | File setup failed | Console logging still works; fix the directory or permissions. |
| Messages missing | Minimum level too high | Lower `minimumLevel` or call `setMinimumLevel()`. |
| `{:03}` prints literally | Format specifiers unsupported | Format the value before passing it. |
| No colors on Windows | Console lacks VT support | Colors are optional; plain output is expected in redirected consoles. |
| Duplicate or interleaved lines | Bypassing the logger | Write through `KEYMIST_LOG_*`; the logger serializes writes. |
