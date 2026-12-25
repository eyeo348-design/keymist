# Core Testing

This document describes the automated testing infrastructure for `keymist_core`,
the Qt-independent Core library. It is a companion to
[Unit testing](UNIT_TESTING.md), which covers the entire test suite
(project-wide). Read this document first when you need to understand, extend,
or run only the Core tests.

## 1. Testing architecture

Core tests live in the `keymist_core_tests` executable, defined in
`tests/core/CMakeLists.txt`. The target links only `keymist_core` (plus the
shared compile options and GoogleTest) — never Qt Widgets, never the UI, and
never the application layer.

| Property | Value |
|----------|-------|
| Target name | `keymist_core_tests` |
| Links | `keymist_core`, `keymist_compile_options`, `keymist_test_support`, `GTest::gtest_main` |
| Qt dependency | None |
| Requires `QApplication` | No |
| Requires a display | No |
| Requires GUI | No |
| Buildable with `KEYMIST_BUILD_APP=OFF` | Yes |

The executable is registered with CTest through
`gtest_discover_tests()`, so each `TEST` and `TEST_F` becomes an individual
CTest entry with independent pass/fail reporting.

## 2. Test framework

Keymist uses [GoogleTest](https://github.com/google/googletest) as its single
unit-testing framework.

| Property | Value |
|----------|-------|
| Framework | GoogleTest |
| Version | 1.14.0 |
| Tag | `v1.14.0` (immutable release tag) |
| License | BSD 3-Clause |
| Resolution | Local `find_package(GTest 1.14)`, or FetchContent checkout of `v1.14.0` |

GoogleTest is a **test-only** dependency. It is configured in
`tests/CMakeLists.txt` via `cmake/TestDependencies.cmake`. Configuring with
`KEYMIST_BUILD_TESTS=OFF` never looks for or downloads it.

## 3. Test directory organization

```
tests/core/
├── CMakeLists.txt          keymist_core_tests target definition
├── errors/
│   └── error_test.cpp
├── logging/
│   └── logging_test.cpp
├── time/
│   ├── framerate_test.cpp
│   ├── samplerate_test.cpp
│   ├── timebase_test.cpp
│   ├── time_conversion_test.cpp
│   └── time_system_test.cpp
├── types/
│   ├── byte_size_test.cpp
│   ├── color_test.cpp
│   ├── geometry_test.cpp
│   ├── ids_test.cpp
│   ├── rational_test.cpp
│   ├── time_range_test.cpp
│   ├── time_value_test.cpp
│   └── version_test.cpp
├── uuid/
│   ├── uuid_generator_test.cpp
│   └── uuid_test.cpp
└── video/
    ├── aspect_ratio_test.cpp
    ├── custom_preset_test.cpp
    ├── framerate_presets_test.cpp
    ├── resolution_presets_test.cpp
    ├── scan_mode_test.cpp
    ├── sequence_config_test.cpp
    ├── video_capabilities_test.cpp
    ├── video_format_test.cpp
    ├── video_profile_test.cpp
    ├── video_resolution_test.cpp
    └── video_system_test.cpp
```

Shared helpers live in `tests/support/` (available to all test targets):

| Helper | Purpose |
|--------|---------|
| `TemporaryDirectory` | RAII unique temporary directory under the OS temp path, removed in the destructor |
| `TestHelpers` | `readFile`, `contains`, `countOccurrences`, `lineCount` for text inspection |

Rules:

- One test file per production header or coherent area.
- Do not create a directory or `CMakeLists.txt` before it contains real tests.
- Keep shared helpers small. Promote to `tests/support/` only when more than
  one suite needs it.
- Tests must not depend on test execution order.

## 4. Core test independence

`keymist_core_tests` is fully independent of the GUI:

- No `QApplication`, `QGuiApplication`, or any Qt Widgets initialization.
- No Main Window, no user interaction, no application startup.
- No Qt at all — the target links `keymist_core` only.
- Headless by default; runs on build machines without a display server.
- Buildable with `KEYMIST_BUILD_APP=OFF`, which excludes Qt entirely.

If a Core module ever acquires an unavoidable external dependency, document and
isolate it rather than silently introducing a GUI dependency.

## 5. CMake configuration

Tests are controlled by the `KEYMIST_BUILD_TESTS` option (default `ON` when
`BUILD_TESTING` is on):

```cmake
include(CTest)
option(KEYMIST_BUILD_TESTS "Build the Keymist test suite" ${BUILD_TESTING})
```

When `ON`, the root `CMakeLists.txt` enables testing and adds
`tests/CMakeLists.txt`, which:

1. Configures GoogleTest via `cmake/TestDependencies.cmake`.
2. Creates the `keymist_test_support` interface target.
3. Adds `tests/core/` (and other module test directories).

The Core target:

```cmake
add_executable(keymist_core_tests
    errors/error_test.cpp
    logging/logging_test.cpp
    time/framerate_test.cpp
    # ... (all Core test files)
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

`GTest::gtest_main` supplies `main()`. Test targets link
`keymist_compile_options`, so they use the same C++20 standard, conformance
flags, and warnings as production code.

## 6. Building Core tests

Windows (Visual Studio 2022, multi-configuration):

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
```

```powershell
cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release
```

Linux (Ninja, single-configuration):

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
```

```bash
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
```

To build without tests at all:

```powershell
cmake --preset windows-msvc-debug -DKEYMIST_BUILD_TESTS=OFF
```

```bash
cmake --preset linux-gcc-debug -DKEYMIST_BUILD_TESTS=OFF
```

On Windows with the multi-configuration generator, the Core test executable is
written to:

```
build/windows-msvc-debug/bin/Debug/keymist_core_tests.exe
build/windows-msvc-release/bin/Release/keymist_core_tests.exe
```

On Linux with the single-configuration generator:

```
build/linux-gcc-debug/bin/keymist_core_tests
build/linux-gcc-release/bin/keymist_core_tests
```

## 7. Running all Core tests

Use the test presets so the configuration and output options match the project:

```powershell
ctest --preset windows-msvc-debug
ctest --preset windows-msvc-release
```

```bash
ctest --preset linux-gcc-debug
ctest --preset linux-gcc-release
```

Without presets:

```powershell
ctest --test-dir build/windows-msvc-debug -C Debug --output-on-failure
```

```bash
ctest --test-dir build/linux-gcc-debug --output-on-failure
```

To run only the Core test executable's tests through CTest, filter by the
discovered suite names (not the executable name):

```powershell
ctest --preset windows-msvc-debug -R "ResultTests|LoggingTests|TimebaseTests|UuidTests|RationalTests"
```

## 8. Running a specific test

List all registered Core tests without running:

```powershell
ctest --preset windows-msvc-debug -N
```

Run one suite:

```powershell
ctest --preset windows-msvc-debug -R LoggingTests --output-on-failure
```

Run one discovered test:

```powershell
ctest --preset windows-msvc-debug -R "LoggingTests.RotatesAndBoundsArchivedFiles" --output-on-failure
```

Or run the test executable directly with GoogleTest filters:

```powershell
build\windows-msvc-debug\bin\Debug\keymist_core_tests.exe --gtest_filter=LoggingTests.*
```

```bash
build/linux-gcc-debug/bin/keymist_core_tests --gtest_filter=TimebaseTests.*
```

## 9. Debugging failures

- Run the executable directly with `--gtest_filter` to iterate quickly without
  CTest overhead.
- Use `--gtest_break_on_failure` to drop into a debugger at the failing
  assertion.
- Use `--gtest_print_time=0` to suppress timing output if it is distracting.
- Core tests are deterministic and do not use real sleeps, timing thresholds,
  or the wall clock. A failure is a real contract violation, not a flake.

## 10. Adding a new test

1. Pick the module directory under `tests/core/`, for example
   `tests/core/time/`.
2. Add a `.cpp` file that includes the header under test and
   `<gtest/gtest.h>`.
3. Write `TEST` cases for independent behavior, or `TEST_F` when every test in
   a group needs the same setup.
4. Add the file to `tests/core/CMakeLists.txt` in the `add_executable(...)`
   list.
5. Reconfigure so CMake sees the new file, then build and run.

Example:

```cpp
#include "keymist/core/time/Timebase.h"

#include <gtest/gtest.h>

TEST(TimebaseTests, RejectsZeroDuration)
{
    const auto result = Timebase::fromSecondsPerTick(
        keymist::core::types::Rational{});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code(),
              keymist::core::errors::ErrorCode::InvalidArgument);
}
```

Naming guidelines:

- Suite name: describes the unit, e.g. `ResultTests`, `TimebaseTests`,
  `UuidTests`.
- Test name: states the behavior, e.g.
  `ReturnsErrorWhenOperationFails`, `PreservesTicksAndTimebase`.
- Test observable behavior, not private implementation details.
- Keep each test focused on one behavior.
- Use `ASSERT_*` when later assertions depend on the condition; `EXPECT_*` when
  the test can continue meaningfully after a failure.

## 11. Fixtures and utilities

`tests/support/` provides:

- **`TemporaryDirectory`** — RAII temporary directory. Use for every filesystem
  test. Never point a test at `%LOCALAPPDATA%\Keymist`,
  `~/.local/share/Keymist`, the source tree, or the build tree.

  ```cpp
  #include "TemporaryDirectory.h"

  TEST(CoreTests, WritesTemporaryFile)
  {
      keymist::test::TemporaryDirectory directory{"keymist-core-test"};
      auto path = directory / "output.bin";
      // ... use path ...
      // Directory is removed automatically when the test returns.
  }
  ```

- **`TestHelpers`** — text inspection helpers (`readFile`, `contains`,
  `countOccurrences`, `lineCount`).

Promote a helper to `tests/support/` only when more than one suite needs it;
otherwise keep it in the test file.

## 12. Integration tests

`tests/integration/` is intentionally absent. The Core library is a collection
of independent value types and services; there are no integrated Core subsystems
to test yet. Add an integration directory only when a real Core integration
scenario exists (for example, a timebase conversion exercised together with a
frame-rate parse).

Do not duplicate unit tests under an integration name.

## 13. Sanitizer configurations

Keymist supports optional AddressSanitizer and UndefinedBehaviorSanitizer for
GCC/Clang development builds:

| Option | Purpose |
|--------|---------|
| `KEYMIST_ENABLE_ASAN` | Enable AddressSanitizer |
| `KEYMIST_ENABLE_UBSAN` | Enable UndefinedBehaviorSanitizer |

These are off by default and are not part of the standard Debug/Release presets.
Enable them explicitly:

```bash
cmake --preset linux-gcc-debug -DKEYMIST_ENABLE_ASAN=ON
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug
```

Do not enable ASAN and UBSAN together unless the toolchain supports it, and do
not add sanitizer configurations to the standard Windows MSVC presets (MSVC
uses its own runtime diagnostics).

## 14. Coverage tooling

Coverage measurement is not wired into the standard CMake presets. Where
practical (GCC/Clang on Linux), measure Core coverage separately from UI
coverage:

```bash
cmake --preset linux-gcc-debug -DCMAKE_CXX_FLAGS="--coverage" \
    -DCMAKE_EXE_LINKER_FLAGS="--coverage"
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug
# Then run gcov/lcov against the Core object files.
```

Exclude generated files and third-party code (GoogleTest) from reports. Do not
fabricate coverage percentages, and do not make arbitrary coverage targets a
substitute for meaningful tests.

## 15. Windows and Linux instructions

### Windows

Use a Developer Command Prompt or Developer PowerShell for Visual Studio 2022:

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug
```

The Core tests do not require Qt, so they build and run with
`KEYMIST_BUILD_APP=OFF` as well:

```powershell
cmake --preset windows-msvc-debug -DKEYMIST_BUILD_APP=OFF -DKEYMIST_BUILD_TESTS=ON
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug
```

### Linux

Use GCC (primary) or Clang (optional):

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug
```

Core tests run headlessly and do not require a display server. Linux
verification is performed in CI; local Linux/GCC/Clang verification depends on
the available toolchain.

## 16. CI behavior

`.github/workflows/ci.yml` configures, builds, and tests Keymist on Windows
(MSVC Debug/Release) and Linux (GCC Debug/Release), plus an informational Linux
Clang Debug job (allowed to fail). The Core tests are included in the full CTest
run for each combination. Qt 6.8.3 is installed from the official distribution,
but the Core tests do not use it.

Test configurations cover the project's supported compilers and platforms without
unnecessarily multiplying CI jobs. Existing CI checks are not disabled.

## 17. Known limitations

- Coverage measurement is not wired into the standard presets (see section 14).
- Sanitizer configurations are available for GCC/Clang but are not part of the
  standard Windows MSVC presets.
- Linux/GCC/Clang verification is performed in CI; local Linux verification
  depends on the available toolchain and is not claimed in this document.
- There are no Core integration tests yet (see section 12). Add them when a
  real Core integration scenario exists.

## 18. Related documentation

- [Unit testing](UNIT_TESTING.md) — project-wide testing infrastructure
- [CMake setup](../architecture/CMAKE_SETUP.md) — build presets and compiler flags
- [Project structure](../architecture/PROJECT_STRUCTURE.md) — target layout and module boundaries
- [Error handling](../architecture/ERROR_HANDLING.md) — `Result`, `Error`, codes
- [Logging system](../architecture/LOGGING_SYSTEM.md) — logger used by tests
