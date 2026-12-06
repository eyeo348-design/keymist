# Coding standards

This document defines the coding conventions for the Keymist codebase. It is
based on the code that already exists in the repository, so following it keeps
new code consistent with the rest of the project.

For how to build and test, see [BUILDING.md](BUILDING.md). For the architecture
and module boundaries, see
[docs/architecture/overview.md](docs/architecture/overview.md) and
[docs/architecture/PROJECT_STRUCTURE.md](docs/architecture/PROJECT_STRUCTURE.md).

These rules are practical defaults, not ceremony. When the surrounding code is
already consistent and reasonable, match it.

## 1. General principles

- **Readability over cleverness.** Write code that a new contributor can follow.
- **Simplicity over unnecessary abstraction.** Do not add an interface, factory,
  or layer until there is a real second use for it.
- **Explicit ownership.** It must be obvious who owns every resource.
- **RAII.** Tie resource lifetime to object lifetime; do not manage memory by
  hand.
- **Clear interfaces.** Small, well-named functions with obvious parameters.
- **Separation of responsibilities.** Keep UI, domain logic, and platform code
  apart, following the module boundaries in section 10.
- **Avoid premature optimization.** Correct and clear first; measure before
  optimizing (section 12).
- **Avoid unnecessary dependencies.** Prefer the standard library and Qt before
  adding a new third-party library (section 14).
- **Keep platform-specific code isolated and guarded**, with Windows and Linux
  both kept working.

## 2. C++ standard

- The project is **C++20**. `CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_STANDARD_REQUIRED
  ON`, and `CMAKE_CXX_EXTENSIONS OFF` are set globally; every target also links
  `keymist_compile_options`, which requires `cxx_std_20`.
- Do **not** use C++23-only library or language features. If you are unsure
  whether a feature is C++20, check a reference or ask before using it.
- Do not rely on compiler-specific language extensions; they are disabled.
- Where the standard library lacks a facility, use the project's own types
  rather than a compiler extension. For example, use the project's `Result` type
  (section 7) instead of `std::expected`, which is not a C++20 feature.
- When a platform-specific assumption is unavoidable, isolate it behind a
  clearly named function or file and document why.

## 3. Naming conventions

The project uses the following conventions. They are consistent across the
existing modules.

| Element | Convention | Example |
| --- | --- | --- |
| Namespace | lowercase, `::`-nested | `keymist::core::errors` |
| Class | PascalCase | `Error`, `ApplicationLifecycle`, `MainWindow` |
| Struct (plain data) | PascalCase | `LogConfig`, `ApplicationPaths` |
| Enum type | PascalCase | `ErrorSeverity`, `LogLevel` |
| Enum value | PascalCase | `ErrorSeverity::Recoverable`, `LogLevel::Warn` |
| Function / method | camelCase | `makeError`, `isEnabled`, `beginInitialization` |
| Local variable | camelCase | `filePath`, `centralWidget` |
| Constant | `k` + PascalCase | `kDefaultLogLevel`, `kMaxArchivedLogFilesLimit` |
| Member variable | camelCase + trailing `_` | `message_`, `state_`, `mainWindow_` |
| Macro | `KEYMIST_` + UPPER_SNAKE | `KEYMIST_LOG_INFO`, `KEYMIST_VERSION` |
| Template parameter | PascalCase | `template <typename T>` |
| Source file (type) | PascalCase, matches the class | `MainWindow.cpp`, `Error.h` |
| Source file (non-type) | lowercase or snake_case | `main.cpp`, `QtLogAdapter.cpp` |
| Test file | snake_case + `_test` | `logging_test.cpp`, `lifecycle_test.cpp` |
| Test support header | PascalCase | `TemporaryDirectory.h` |

Notes:

- Booleans read as predicates: `isReady()`, `hasFailure()`, `isFileEnabled()`.
- Prefer `[[nodiscard]]` on accessors and factory functions that return a value
  the caller must not ignore, as the existing code does.
- Mark single-argument constructors `explicit` unless implicit conversion is
  intended.

Illustrative example:

```cpp
namespace keymist::core::logging
{

// Severity levels are ordered from most verbose to most severe.
enum class LogLevel : int
{
    Trace = 0,
    Info = 2,
    Error = 4,
};

inline constexpr LogLevel kDefaultLogLevel = LogLevel::Info;

} // namespace keymist::core::logging
```

## 4. Formatting

Formatting is defined by the repository's `.clang-format` and `.editorconfig`.
Do not reformat unrelated code in a change.

- **Indentation:** 4 spaces. Never tabs.
- **Braces:** Allman style — opening brace on its own line for namespaces,
  classes, functions, control statements, and `switch`/`case` blocks.
- **Line length:** 100 columns (soft limit). Wrap long parameter lists and
  expressions rather than exceeding it.
- **Pointers and references** bind to the name: `QWidget *parent`,
  `const Error &error`.
- **Namespaces:** no extra indentation inside a namespace; close with a comment:
  `} // namespace keymist::core::errors`.
- **Include order** (each group separated by a blank line):
  1. the matching header, for a `.cpp` file;
  2. project headers, in quotes, e.g. `"keymist/core/errors/Error.h"`;
  3. Qt headers, e.g. `<QMainWindow>`;
  4. standard library headers, e.g. `<string>`.
- **Blank lines** separate logical groups inside a function; do not use them to
  pad out short code.
- Use `clang-format` on changed files when available:

  ```bash
  clang-format -i path/to/file.cpp path/to/file.h
  ```

The `.editorconfig` requires UTF-8, LF line endings, a final newline, and no
trailing whitespace (except in Markdown).

## 5. Header and source organization

- Use `#pragma once` for header guards, as the whole repository does. Do not mix
  in `#ifndef` guards.
- Header include paths follow the module: public headers are included as
  `"keymist/<module>/..."` (for example `"keymist/core/logging/Logger.h"`).
  Private application headers are included as `"application/..."`.
- **Include what you use.** Every header must include what it needs and must not
  depend on transitive includes.
- **Avoid unnecessary includes.** Forward-declare where practical; for example,
  a header that only stores a `QWidget *` can forward-declare `QWidget` instead
  of including it.
- **Keep public interfaces minimal.** Do not expose internal implementation
  types in a public header. Implementation-only headers live next to their
  `.cpp` file, as `LogFormatter.h` does under `src/core/src/logging/`.
- **Avoid circular includes.** Module dependency direction is defined in
  section 10; do not create cycles.
- Keep the public interface stable. Changing it means updating every caller and
  the tests.

Illustrative example:

```cpp
#pragma once

#include "keymist/core/errors/Error.h"

#include <string_view>

namespace keymist::core::errors
{

[[nodiscard]] bool isRecoverable(const Error &error) noexcept;

} // namespace keymist::core::errors
```

## 6. Memory management and ownership

- **Prefer automatic storage.** Create values on the stack unless dynamic
  lifetime is required.
- **`std::unique_ptr` for exclusive ownership.** The application owns the main
  window this way: `std::unique_ptr<ui::MainWindow> mainWindow_;`.
- **`std::shared_ptr` only for genuine shared ownership.** Nothing in Keymist
  requires it today; do not reach for it by default.
- **`std::weak_ptr`** to observe a `shared_ptr`-owned object without extending
  its lifetime.
- **References and raw pointers are non-owning.** Use `const T &` for a
  required, non-owning parameter, and `T *` when it may be null or when it is a
  Qt parent-child pointer.
- Raw pointers are **not** forbidden. Ownership must be clear from context: a Qt
  child pointer owned by its parent, or a non-owning observer, is fine.
- Avoid unnecessary dynamic allocation in hot paths (section 12).
- Do not write manual `new`/`delete` outside Qt's parent-child model. When you
  do use Qt's model, parent the object immediately, as `MainWindow` does:

  ```cpp
  // Illustrative: Qt owns the central widget through its parent.
  auto *central = new QWidget(this);
  setCentralWidget(central);
  ```

- Do not mix Qt ownership and smart-pointer ownership carelessly. If a widget is
  owned by a Qt parent, do not also hold it in a `std::unique_ptr`.

## 7. Error handling

Keymist has a centralized error system in `keymist::core::errors`
([docs/architecture/ERROR_HANDLING.md](docs/architecture/ERROR_HANDLING.md)). Use
it; do not introduce a second error mechanism.

- **Expected operational failures are represented by `Result`**, not exceptions.
  A function that can fail returns `Result<T>` or `Result<void>`.

  ```cpp
  #include "keymist/core/errors/Result.h"

  // Illustrative: an operation that reports its outcome with Result.
  keymist::core::errors::Result<void> openProject(const std::filesystem::path &path);
  ```

- **Create errors with `makeError`.** It captures the source location
  automatically. Add context as the error crosses boundaries:

  ```cpp
  // Illustrative: preserve code/category and add context.
  return core::errors::Result<void>::failure(
      core::errors::makeError(core::errors::ErrorCode::FileNotFound, "Project not found")
          .withModule("project")
          .withContext("while opening the project"));
  ```

- **Propagate by returning the error**, not by re-creating it:

  ```cpp
  // Illustrative.
  auto result = loadFromDisk(path);
  if (!result)
  {
      return result.error();
  }
  ```

- **Report once, at the handling layer.** Call `core::errors::report(error)` (or
  `report(error, context)`) only where the failure is finally handled. Constructing
  or propagating an `Error` never logs. Do not log the same error at every layer.
- **Exceptions are for exceptional conditions**, such as `std::bad_alloc` or an
  invariant violation. Do not use exceptions for ordinary control flow or for
  failures that `Result` can represent.
- **At boundaries, convert exceptions** with `core::errors::fromException` and
  report them, as `main()` and the application lifecycle do.
- Never silently ignore a failure. If a failure is genuinely acceptable, handle
  it explicitly and comment why.

## 8. Logging

Keymist has a centralized logger in `keymist::core::logging`
([docs/architecture/LOGGING_SYSTEM.md](docs/architecture/LOGGING_SYSTEM.md)). Use
it; do not scatter `std::cout`/`std::cerr` through production code.

- Use the macros, which capture the source location:
  `KEYMIST_LOG_TRACE`, `KEYMIST_LOG_DEBUG`, `KEYMIST_LOG_INFO`,
  `KEYMIST_LOG_WARN`, `KEYMIST_LOG_ERROR`, `KEYMIST_LOG_CRITICAL`.
- The macros check the level before formatting, so disabled messages are cheap.
  The format string uses `{}` placeholders:

  ```cpp
  // Illustrative.
  KEYMIST_LOG_INFO("Loaded project '{}' with {} tracks", name, trackCount);
  ```

- Choose the level deliberately:
  - `Trace`/`Debug`: development detail.
  - `Info`: normal lifecycle and state changes.
  - `Warn`: recoverable problems worth attention.
  - `Error`: an operation failed.
  - `Critical`: a severe failure or imminent shutdown.
- Log **what happened and enough context to diagnose it**, not a restatement of
  the code.
- **Do not log the same event twice.** Log at the layer that handles it. Error
  reporting goes through `core::errors::report`, not a second log call.
- **Do not log sensitive information** (user file contents, credentials, tokens,
  personal paths beyond what is needed for diagnostics).
- Standard output is fine in tests and in command-line tooling, but application
  code uses the logger.

## 9. Qt 6 Widgets guidelines

- Use **Qt Widgets** for the UI. Do not introduce QML.
- Derive widgets from the appropriate Qt base class and mark them `final` when
  not intended for further inheritance, as `MainWindow` does.
- **Respect QObject parent-child ownership.** Parent widgets so Qt destroys them
  automatically. Do not delete a parented child yourself.
- Use **signals and slots** for communication between objects:

  ```cpp
  // Illustrative: connect a signal to a slot.
  connect(timelineWidget, &TimelineWidget::playheadMoved,
          this, &PreviewPanel::onPlayheadMoved);
  ```

  Prefer the pointer-to-member `connect` syntax, which is checked at compile
  time. Avoid the string-based `SIGNAL`/`SLOT` macros in new code.
- **Keep business logic out of widgets.** A widget displays and collects input;
  media processing, project logic, and timeline algorithms live in their own
  modules.
- **Keep expensive work off the GUI thread.** Do not block the event loop with
  long operations (section 11).
- **Update UI objects on the GUI thread only.** A worker thread must deliver
  results back to the GUI thread (for example through a queued signal) rather
  than touching widgets directly.
- Use `QStringLiteral` for literal strings and `QString::fromUtf8` for text that
  originates as UTF-8.
- Do not add Qt includes or Qt types to `keymist_core`. Core stays Qt-independent.

## 10. Architecture and module boundaries

The dependency direction is defined in
[docs/architecture/overview.md](docs/architecture/overview.md). Only the modules
that exist are relevant today:

| Module | Responsibility | May depend on |
| --- | --- | --- |
| `core` (`keymist_core`) | Qt-independent foundations: logging, error handling, value types, timebase system, frame-rate/video-standards system, UUID generation | standard library, Threads, platform system libraries |
| `app` (`keymist_lifecycle`, `keymist`) | Composition root, lifecycle, process boundary | core, ui |
| `ui` (`keymist_ui`) | Qt 6 Widgets interface | core, Qt |

Rules:

- **`core` must not depend on Qt** or on any other Keymist module.
- **`ui` must not own media, project, timeline, audio, or effects logic.** It
  presents and edits data through interfaces owned by other modules.
- **`app` wires modules together** and contains no domain logic.
- The planned modules (`media`, `project`, `timeline`, `audio`, `effects`) are
  reserved boundaries with no code yet. When they are implemented, `media` owns
  all FFmpeg usage, and the UI must not link FFmpeg directly.
- **Do not create circular dependencies.** If two modules need each other,
  introduce a small interface in the lower module or move the shared type down.
- **Do not add abstractions for hypothetical future features.** Add an interface
  when there is a real second implementation or a real need to decouple.

## 11. Threading and concurrency

- **Avoid shared mutable state.** Prefer passing data by value or by
  move where practical.
- **Protect shared state** with a mutex or atomic. The logger, for example,
  serializes writes so concurrent logging never interleaves output.
- **Avoid unnecessary locks.** Do not hold a lock across an expensive operation
  or a call into unknown code.
- **Keep lock scopes small.** Acquire, update, release.
- **Never block the GUI thread** with I/O, decoding, or other long work.
- **Do not detach threads** for application-managed work. Own the thread and
  join it during shutdown.
- **Support clear cancellation and shutdown.** Components that own workers must
  stop accepting new work, signal cancellation, join with a defined policy, and
  release resources in reverse order, as the application lifecycle does
  ([docs/architecture/APPLICATION_LIFECYCLE.md](docs/architecture/APPLICATION_LIFECYCLE.md)).
- **Never force-terminate a thread.** Use cooperative cancellation.
- Register worker cleanup with the application lifecycle so it runs before the
  resources the workers depend on are released.

## 12. Performance guidelines

Keymist should stay usable on low- and mid-range hardware.

- **Avoid unnecessary copies of large buffers** such as media samples. Prefer
  `const T &` parameters and `std::move` when transferring ownership.
- **Use move semantics** for types that own resources, and mark move operations
  `noexcept` where they are.
- **Avoid repeated expensive allocations in hot paths.** Reuse buffers when it
  is clearly beneficial; do not add complexity for speculative gains.
- **Measure before optimizing.** Do not add custom allocators, lock-free
  structures, or micro-optimizations without evidence that they help.
- **Keep the UI responsive.** Do not perform expensive synchronous disk or
  decode operations inside UI event handlers.
- **Consider memory usage** when handling media; release large buffers as soon
  as they are no longer needed.

## 13. Testing standards

Tests use GoogleTest with CTest
([docs/development/UNIT_TESTING.md](docs/development/UNIT_TESTING.md)).

- Name the suite after the unit and the test after the behavior:
  `TEST(LogLevelTests, FiltersMessagesBelowMinimumLevel)`.
- Use **Arrange / Act / Assert** structure. Keep one behavior per test.
- Prefer observable behavior over implementation details.
- Use `EXPECT_*` to keep checking after a failure, and `ASSERT_*` when later
  assertions depend on the condition.
- Add a message with `<<` when it makes a failure easier to diagnose.
- **Isolate tests.** Each test creates what it needs and cleans up. Do not rely
  on execution order or shared mutable state.
- **Use `keymist::test::TemporaryDirectory`** for any filesystem test; never
  write into the real Keymist application directories, the source tree, or the
  build tree.
- Keep tests **deterministic**. Avoid real sleeps and timing thresholds.
- **Do not access the network** in ordinary unit tests.
- **Test error cases**, not only the happy path.
- Tests must not require a GUI. The core and lifecycle suites are headless.

Illustrative test:

```cpp
#include "keymist/core/errors/Result.h"

#include <gtest/gtest.h>

namespace
{
using keymist::core::errors::ErrorCode;
using keymist::core::errors::Result;
using keymist::core::errors::makeError;

TEST(ResultTests, ReportsErrorWhenOperationFails)
{
    const Result<int> result = makeError(ErrorCode::FileNotFound, "missing");

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), ErrorCode::FileNotFound);
}
} // namespace
```

## 14. Dependency and licensing rules

Adding a dependency is a reviewed decision, not a convenience.

Before adding a dependency:

1. Justify it — there must be a real implementation need, not a hypothetical one.
2. Check the license against
   [docs/development/LICENSING_POLICY.md](docs/development/LICENSING_POLICY.md).
3. Pin an exact version or immutable commit, and record it in
   `cmake/Dependencies.cmake`.
4. Review its transitive dependencies.
5. Update [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) with the component,
   version, license, and license text.
6. Update [docs/development/DEPENDENCY_MANAGEMENT.md](docs/development/DEPENDENCY_MANAGEMENT.md).

Prefer the standard library and Qt over a new library. Do not add a second
library for something an existing dependency already provides. GPL and AGPL
dependencies must not be added to distributed targets without an explicit
licensing decision. See the audit in
[docs/development/LICENSE_AUDIT.md](docs/development/LICENSE_AUDIT.md).

## 15. Comments and documentation

- Prefer clear code over comments. When a comment is needed, explain **why**:
  - a non-obvious decision;
  - an important invariant;
  - a non-obvious algorithm;
  - a platform-specific workaround;
  - a complex ownership or threading constraint.
- **Do not restate the code.** `// increment i` adds nothing.
- Document the public interface of a type or function where its contract is not
  obvious: what it does, what it returns, and any preconditions.
- Keep comments accurate. A stale comment is worse than none.
- Use `TODO`/`FIXME` sparingly and only with enough context to act on.

The existing headers show the intended level of comment: short blocks that
explain purpose, ownership, and edge cases, not line-by-line narration.

## 16. Code examples

The examples in this document are **illustrative** and show style and structure;
they are not copied from the project and may not compile as written.

A well-structured class: small interface, explicit ownership, clear contract.

```cpp
// Illustrative.
#pragma once

#include "keymist/core/errors/Result.h"

#include <filesystem>
#include <string>

namespace keymist::project
{

// Loads a project from disk. The caller owns the returned value.
class ProjectLoader final
{
public:
    [[nodiscard]] core::errors::Result<std::string> load(const std::filesystem::path &path) const;
};

} // namespace keymist::project
```

A clean function: focused, named for what it does, returns a `Result`.

```cpp
// Illustrative.
core::errors::Result<std::string> ProjectLoader::load(const std::filesystem::path &path) const
{
    if (!std::filesystem::exists(path))
    {
        return core::errors::Result<std::string>::failure(
            core::errors::makeError(core::errors::ErrorCode::FileNotFound, "Project not found")
                .withModule("project")
                .withContext("while opening the project"));
    }

    return std::string{"<project data>"};
}
```

Error propagation with the existing `Result` abstraction:

```cpp
// Illustrative.
core::errors::Result<void> importProject(const std::filesystem::path &path)
{
    ProjectLoader loader;
    auto project = loader.load(path);
    if (!project)
    {
        return core::errors::Result<void>::failure(project.error());
    }

    return core::errors::Result<void>::success();
}
```

Smart-pointer ownership: exclusive ownership through `std::unique_ptr`.

```cpp
// Illustrative.
#include <memory>

std::unique_ptr<ProjectLoader> loader = std::make_unique<ProjectLoader>();
```

A GoogleTest test (see section 13 for a full example):

```cpp
// Illustrative.
TEST(ProjectLoaderTests, ReturnsFileNotFoundWhenMissing)
{
    ProjectLoader loader;
    const auto result = loader.load("does-not-exist.kmp");

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(), keymist::core::errors::ErrorCode::FileNotFound);
}
```

Correct Qt signal/slot usage with pointer-to-member syntax:

```cpp
// Illustrative.
class TimelineWidget final : public QWidget
{
    Q_OBJECT

signals:
    void playheadMoved(int frame);

public slots:
    void onSeekRequested(int frame);
};

// In the owning object's constructor:
connect(timelineWidget, &TimelineWidget::playheadMoved,
        previewPanel, &PreviewPanel::onPlayheadMoved);
```
