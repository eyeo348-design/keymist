# Unit testing

Keymist uses [GoogleTest](https://github.com/google/googletest) as its single
unit-testing framework. Tests are ordinary CMake targets, are registered with
CTest through GoogleTest discovery, and never link into production binaries.
The core and lifecycle suites do not use Qt, so they run headlessly on build
machines without a display.

This document covers the implemented testing infrastructure. For build presets
and compiler flags, see [CMake setup](CMAKE_SETUP.md). For the systems under
test, see [Logging system](../architecture/LOGGING_SYSTEM.md),
[Error handling](../architecture/ERROR_HANDLING.md), and
[Application lifecycle](../architecture/APPLICATION_LIFECYCLE.md).

## 1. Testing architecture

The suite is split by module, and each test executable links only the module it
tests:

| Target | Contents | Links | Qt |
| --- | --- | --- | --- |
| `keymist_core_tests` | Logging, error-handling, core-type, UUID, timebase, and frame-rate/video suites | `keymist_core`, `GTest::gtest_main` | No |
| `keymist_commands_tests` | Command IDs, registry, execution, and shortcut suites | `keymist_commands`, `keymist_core`, `GTest::gtest_main` | No |
| `keymist_media_tests` | Media model, probing, and fake-ffprobe suites | `keymist_media`, `keymist_core`, `GTest::gtest_main` | No |
| `keymist_project_tests` | Project and timeline domain-model suites | `keymist_project`, `keymist_media`, `keymist_core`, `GTest::gtest_main` | No |
| `keymist_project_io_tests` | Project-file round-trip, schema, path, and filesystem suites | `keymist_project_io`, `keymist_project`, `keymist_media`, `keymist_core`, `GTest::gtest_main` | No |
| `keymist_application_tests` | Project session, media import, timeline service, command bridge, service ownership, and Qt-free settings draft/gateway suites | `keymist_application`, `keymist_commands`, `keymist_project_io`, `keymist_project`, `keymist_media`, `keymist_core`, `GTest::gtest_main` | No |
| `keymist_app_tests` | Application lifecycle and application command-definition suites | `keymist_lifecycle`, `GTest::gtest_main` | No |
| `keymist_configuration_tests` | Concrete INI configuration adapter and settings-draft integration suites | `keymist_configuration`, `keymist_lifecycle`, `GTest::gtest_main` | Core only |
| `keymist_ui_tests` | Registry-backed `CommandAction` adapter suites (built only when `keymist_ui` exists) | `keymist_ui`, `keymist_commands`, `keymist_core`, `GTest::gtest`, `Qt6::Widgets` | Widgets, `offscreen` |
| `keymist_cpp20_check` | C++20 toolchain probe | `keymist_compile_options` | No |
| `keymist_architecture_boundaries` | CMake-script check of the generated production target dependency manifest | none (not a compiled executable) | No |

`keymist_cpp20_check` is a standalone environment check rather than a unit test.
It verifies that the selected compiler and standard library provide the C++20
features Keymist relies on and prints what it found. It is registered with CTest
as a single test named `cpp20_check`.

GoogleTest is a **test-only** dependency. It is resolved from
`tests/CMakeLists.txt`, so configuring with `KEYMIST_BUILD_TESTS=OFF` never looks
for or downloads it. Production targets (`keymist_core`, `keymist_lifecycle`,
`keymist_configuration`, `keymist_ui`, `keymist`) have no dependency on
GoogleTest.

`gtest_discover_tests()` runs each test executable after it is built and
registers every `TEST` and `TEST_F` as an individual CTest test. This gives
per-test pass/fail reporting and lets `ctest -R` select one behavior.

The architecture boundary test is a separate non-GoogleTest CTest entry.
`cmake/ArchitectureChecks.cmake` is included at the end of the root
`CMakeLists.txt`; when tests are enabled, it writes
`keymist-architecture-manifest.txt` from the actual CMake link and interface
properties of the production targets and adds
`keymist_architecture_boundaries`, which runs `cmake/CheckArchitecture.cmake`
to reject Qt on non-presentation targets, public Qt dependencies on
`keymist_configuration`, and disallowed target edges. It reads the target graph
rather than source text, so it catches dependency leaks introduced through
CMake and also runs when `KEYMIST_BUILD_APP=OFF` for every Qt-free target that
exists. Run it alone with:

```powershell
ctest --test-dir build/windows-msvc-debug -C Debug -R keymist_architecture_boundaries -V
```

When a production target changes its link scope, keep the manifest target list
and allowed dependency tables in those two CMake scripts in sync with
[Project structure](../architecture/PROJECT_STRUCTURE.md#5-dependency-direction).

## 2. GoogleTest version

- Version: **1.14.0**.
- Tag: `v1.14.0` (an immutable release tag, never a development branch).
- Minimum CMake for the project: 3.21, which satisfies GoogleTest 1.14.

Resolution order in `cmake/TestDependencies.cmake`:

1. `find_package(GTest 1.14 QUIET)` for a locally installed GoogleTest.
2. If not found and `KEYMIST_FETCH_GOOGLETEST` is `ON` (the default), fetch the
   pinned `v1.14.0` tag with `FetchContent`.
3. If not found and fetching is disabled, configuration fails with instructions
   instead of silently building without tests.

The fetched sources live in the build tree (`build/<preset>/_deps/googletest-*`)
and are not committed. To require a local installation:

```powershell
cmake --preset windows-msvc-debug -DKEYMIST_FETCH_GOOGLETEST=OFF
```

```bash
cmake --preset linux-gcc-debug -DKEYMIST_FETCH_GOOGLETEST=OFF
```

## 3. License information

GoogleTest is distributed under the **BSD 3-Clause License**:

```text
Copyright 2008, Google Inc.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

* Redistributions of source code must retain the above copyright notice, this
  list of conditions and the following disclaimer.
* Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.
* Neither the name of Google Inc. nor the names of its contributors may be used
  to endorse or promote products derived from this software without specific
  prior written permission.
```

The complete text is in the `LICENSE` file of the fetched GoogleTest sources.
Because the dependency is fetched at configure time rather than copied into the
repository, that upstream notice is preserved with the sources.

GoogleTest's license applies to the testing dependency only. It does not change
or replace the license of the Keymist application; Keymist's own license is
defined by the repository's top-level `LICENSE` file.

## 4. CMake integration

The root `CMakeLists.txt` uses CTest to define the option and enable testing:

```cmake
include(CTest)
option(KEYMIST_BUILD_TESTS "Build the Keymist test suite" ${BUILD_TESTING})
```

Testing is enabled once. `include(CTest)` calls `enable_testing()` when
`BUILD_TESTING` is `ON`; if a caller forces `KEYMIST_BUILD_TESTS=ON` while
`BUILD_TESTING=OFF`, the root enables testing explicitly. Tests are added only
when the option is on:

```cmake
if(KEYMIST_BUILD_TESTS)
    add_subdirectory(tests)
endif()
```

`tests/CMakeLists.txt` configures the test-only dependency and the shared
helpers, then adds the module directories:

```cmake
include(TestDependencies)
include(GoogleTest)

add_library(keymist_test_support INTERFACE)
target_include_directories(keymist_test_support INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/support"
)

add_subdirectory(cpp20)
add_subdirectory(core)
add_subdirectory(app)
```

Each module target links `GTest::gtest_main`, which supplies the `main()`
function, and registers its tests with discovery:

```cmake
add_executable(keymist_core_tests
    logging/logging_test.cpp
    errors/error_test.cpp
)

target_link_libraries(keymist_core_tests PRIVATE
    keymist_core
    keymist_compile_options
    keymist_test_support
    GTest::gtest_main
)

gtest_discover_tests(keymist_core_tests
    DISCOVERY_TIMEOUT 30
)
```

Key points:

- `GTest::gtest` and `GTest::gtest_main` are imported targets. Linking
  `GTest::gtest_main` also brings in `GTest::gtest`.
- Test targets link `keymist_compile_options`, so they use the same C++20
  standard, conformance flags, and warnings as production code.
- Tests link `keymist_test_support`, a header-only interface target for the
  shared helpers in `tests/support/`.
- Discovery is deferred until the test executable exists, so it works with
  Visual Studio and with Ninja or Unix Makefiles.

## 5. Test directory organization

```text
tests/
├── CMakeLists.txt              Configures GoogleTest and test subdirectories
├── support/
│   ├── TemporaryDirectory.h    RAII temporary directory for filesystem tests
│   └── TestHelpers.h           readFile, contains, countOccurrences, lineCount
├── cpp20/
│   ├── CMakeLists.txt
│   └── cpp20_check.cpp         Standalone toolchain probe
├── core/                       Qt-free core suites
├── commands/                   Qt-free command suites
├── media/                      Qt-free media and probing suites
├── project/                    Qt-free project/timeline model suites
├── project_io/                 Qt-free project-file suites
├── application/                Qt-free application service and settings-workflow suites
└── app/
    ├── CMakeLists.txt
    ├── configuration/          Headless Qt Core configuration adapter suites
    ├── lifecycle/              Qt-free lifecycle suites
    ├── commands/               Application command definitions (Qt-free) and Qt action-adapter suites
```

Rules:

- One directory per module, with subdirectories for coherent areas as a module
  grows.
- Test code is separate from production code and is never installed.
- Do not create a directory or `CMakeLists.txt` before it contains real tests.
- `tests/integration/` is intentionally absent: there are no integrated
  subsystems to test yet. Add it when a real integration scenario exists.
- Keep shared helpers small. Put a helper in `tests/support/` only when more
  than one suite needs it; otherwise keep it in the test file.

## 6. How to create a new unit test

1. Pick the module directory, for example `tests/core/logging/`.
2. Add a `.cpp` file that includes the header under test and `<gtest/gtest.h>`.
3. Write `TEST` cases for independent behavior, or `TEST_F` when every test in
   a group needs the same setup.
4. Add the file to the module executable in that directory's `CMakeLists.txt`.
   If the module has no test executable yet, create one and register it with
   `gtest_discover_tests()`.
5. Reconfigure so CMake sees the new file, then build and run the tests.

Example:

```cpp
#include "keymist/core/logging/LogLevel.h"

#include <gtest/gtest.h>

TEST(LogLevelTests, ProvidesStableLabels)
{
    using keymist::core::logging::LogLevel;
    using keymist::core::logging::toString;

    EXPECT_EQ(toString(LogLevel::Info), "INFO");
    EXPECT_EQ(toString(LogLevel::Critical), "CRITICAL");
}
```

Naming guidelines:

- Use a suite name that describes the unit, such as `ResultTests` or
  `LifecycleTests`.
- Use a test name that states the behavior, such as
  `ReturnsErrorWhenOperationFails`.
- Test observable behavior, not private implementation details.
- Keep each test focused on one behavior.
- Use `ASSERT_*` when later assertions depend on the condition, and `EXPECT_*`
  when the test can continue meaningfully after a failure.
- Add a message with `<<` when it makes a failure easier to diagnose.

## 7. How to build tests

Tests are built with the normal configure and build presets. GoogleTest is
downloaded on the first configure when it is not installed.

Windows (Visual Studio 2022, multi-configuration):

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
```

Linux (Ninja, single-configuration):

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
```

To build without tests at all:

```powershell
cmake --preset windows-msvc-debug -DKEYMIST_BUILD_TESTS=OFF
cmake --build --preset windows-msvc-debug
```

```bash
cmake --preset linux-gcc-debug -DKEYMIST_BUILD_TESTS=OFF
cmake --build --preset linux-gcc-debug
```

Test executable names include `keymist_core_tests`,
`keymist_commands_tests`, `keymist_media_tests`, `keymist_project_tests`,
`keymist_project_io_tests`, `keymist_application_tests`,
`keymist_app_tests`, and conditionally `keymist_configuration_tests` and
`keymist_ui_tests`. On Windows they are written to
`build/windows-msvc-debug/bin/Debug/` and on Linux to
`build/linux-gcc-debug/bin/`, with `.exe` on Windows. The Qt-free suites build
with `KEYMIST_BUILD_APP=OFF`; the configuration and UI test targets exist only
when Qt 6 is configured/available.

## 8. How to run all tests

Use the test presets so the configuration and output options match the project:

```powershell
ctest --preset windows-msvc-debug
ctest --preset windows-msvc-release
```

```bash
ctest --preset linux-gcc-debug
ctest --preset linux-gcc-release
```

```bash
# Only when clang++ is installed
ctest --preset linux-clang-debug
ctest --preset linux-clang-release
```

Without presets, pass the build directory and configuration explicitly:

```powershell
ctest --test-dir build/windows-msvc-debug -C Debug --output-on-failure
```

```bash
ctest --test-dir build/linux-gcc-debug --output-on-failure
```

The full suite contains the `cpp20_check` probe plus every discovered GoogleTest
case. It runs in a few seconds and does not require a display.

## 9. How to run specific tests

CTest matches the `-R` argument as a regular expression against discovered test
names. Use the suite prefix to run one area:

```powershell
ctest --preset windows-msvc-debug -R LoggingTests
ctest --preset windows-msvc-debug -R ResultTests
ctest --preset windows-msvc-debug -R LifecycleTests
ctest --preset windows-msvc-debug -R ConfigurationServiceTests
ctest --preset windows-msvc-debug -R SettingsDraftTests
```

A single discovered test:

```powershell
ctest --preset windows-msvc-debug -R "LoggingTests.RotatesAndBoundsArchivedFiles" --output-on-failure
```

List every registered test without running it:

```powershell
ctest --preset windows-msvc-debug -N
```

You can also run a test executable directly and use GoogleTest's own filters,
which is convenient while iterating:

```powershell
build\windows-msvc-debug\bin\Debug\keymist_core_tests.exe --gtest_filter=ResultTests.*
build\windows-msvc-debug\bin\Debug\keymist_app_tests.exe --gtest_filter=LifecycleTests.ShutdownIsIdempotent
```

```bash
build/linux-gcc-debug/bin/keymist_core_tests --gtest_filter=ResultTests.*
```

## 10. Debug and Release testing

Both configurations are first-class. Run the matching build and test presets:

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug

cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release
```

Debug builds keep symbols and the Debug runtime, which makes failures easier to
diagnose. Release builds use the optimized `-O2` settings documented in
[CMake setup](CMAKE_SETUP.md), so they catch optimization-sensitive problems.

Tests are written against observable behavior and do not depend on `NDEBUG`,
`assert()`, or a particular optimization level. On multi-configuration
generators, `-C Debug` or `-C Release` selects the configuration; on
single-configuration generators the configuration is fixed at configure time.

## 11. Temporary directory usage

Filesystem tests must write only to a unique directory under the operating
system's temporary directory. Use the RAII helper:

```cpp
#include "TemporaryDirectory.h"

TEST(LoggingTests, WritesFile)
{
    keymist::test::TemporaryDirectory directory{"keymist-logging-test"};

    // Use directory.path() or directory / "file.log".
    // The directory and its contents are removed when the test returns, even
    // when an assertion fails.
}
```

The helper:

- Uses `std::filesystem::temp_directory_path()`.
- Adds a process-unique counter and a steady-clock value to the name.
- Removes the directory recursively in its destructor.
- Is non-copyable and non-movable, so it cannot be shared accidentally.

Never point a test at `%LOCALAPPDATA%\Keymist`, `~/.local/share/Keymist`, the
source tree, or the build tree. Tests must not modify a developer's real
configuration or logs.

## 12. Test isolation rules

- Each test creates the state it needs and cleans it up. Do not rely on test
  execution order.
- Do not share mutable global state between tests. The logger is a process-wide
  singleton, so logging and reporting tests initialize it in setup and shut it
  down in teardown, or explicitly before reading files.
- Use `TemporaryDirectory` for every file, and remove it automatically.
- Do not depend on absolute paths, the current working directory, the host
  time zone, or the machine's locale.
- Do not access the network in ordinary unit tests.
- Do not require a GUI or a display for core and lifecycle tests.
- Prefer a fixture only when several tests need identical setup. Otherwise keep
  setup inside the single test.
- Keep tests deterministic: avoid real sleeps and timing thresholds. The
  concurrency tests check invariants (line counts and well-formed lines), not
  scheduling order.

## 13. Optional stress testing

The default suite stays fast enough to run on every change, including on a
machine with 8 GB of RAM. The existing concurrency tests are deliberately small
(4 threads, 50 messages each) and are part of the normal run because thread
safety is a real behavior of the logger.

If a heavier stress or benchmark test is added:

- Do not run it as part of the default suite.
- Mark it with GoogleTest's `DISABLED_` prefix or exclude it with a CTest
  label/filter, and document how to enable it.
- Keep stress tests out of `keymist_core_tests` if they would dominate its
  runtime; give them their own executable.
- Do not add a benchmarking framework until a concrete performance question
  requires one.

Run a specific heavy test manually, for example:

```powershell
build\windows-msvc-debug\bin\Debug\keymist_core_tests.exe --gtest_also_run_disabled_tests --gtest_filter=StressTests.*
```

## 14. Future Qt testing strategy

Qt Test is **not** a dependency today. The existing core and lifecycle behavior
is Qt-independent, and the application boundary is exercised by running the
application rather than by a GUI test. Adding Qt Test now would force test
binaries to link Qt without testing anything that needs it.

Introduce Qt Test only when a Qt-specific behavior needs coverage, for example:

- Signal and slot wiring in a widget or model.
- A custom `QAbstractItemModel` implementation.
- File dialogs or settings adapters that depend on Qt types.

When that happens:

- Add a separate target such as `keymist_ui_tests` that links Qt and Qt Test.
- Keep `keymist_core_tests` and `keymist_app_tests` free of Qt.
- Use the `offscreen` platform plugin so tests remain headless:
  `QT_QPA_PLATFORM=offscreen`.
- Register the target with CTest, ideally through discovery or explicit
  `add_test()` entries.
- Document the new dependency and why it is needed.

Do not convert every test to Qt Test, and do not make the core suites initialize
a GUI.
