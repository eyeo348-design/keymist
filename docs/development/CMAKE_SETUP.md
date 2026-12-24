# CMake build system

Keymist uses CMake 3.21 or newer with C++20. The build is fully out-of-source:
every preset writes into its own directory under `build/`, which Git ignores.

This document covers tooling requirements, the preset workflow, the available
options, how to extend the build, and how to diagnose common failures.
Optimization, debug symbols, runtime libraries, sanitizers, and flag inspection
are covered in [Debug and Release configurations](BUILD_CONFIGURATIONS.md).

## 1. CMake installation requirements

| Requirement | Value |
| --- | --- |
| Minimum CMake version | 3.21 |
| Presets schema used | 3 |
| Verified with | CMake 4.4.4 |
| Generators | Visual Studio 17 2022 (Windows), Ninja (Linux) |
| Build configurations | Debug, Release |

`CMakePresets.json` declares schema version 3 because the project minimum is
CMake 3.21. Build presets and test presets were added in schema 2, and schema 3
adds the `condition` object. Schema 6 requires CMake 3.25, which would raise the
project minimum, so it is deliberately not used.

Check the installed version:

```powershell
cmake --version
```

On Windows, install CMake with the Visual Studio Installer (it ships a recent
version) or from <https://cmake.org/download/>. On Linux, use the distribution
package or the Kitware APT repository if the packaged version is older than
3.21.

## 2. Required compiler tools

| Compiler | Minimum | Platform | Notes |
| --- | --- | --- | --- |
| MSVC | 19.30 (Visual Studio 2022 17.0) | Windows | `/W4`, `/permissive-`, `/Zc:__cplusplus` |
| GCC | 11.0 | Linux | `-Wall -Wextra -Wpedantic` |
| Clang | 14.0 | Linux | `-Wall -Wextra -Wpedantic` |

`cmake/CompilerOptions.cmake` rejects other compiler families and versions
below these minimums with a fatal error, so the project never silently falls
back to an older language standard.

Ninja is optional but recommended. The Linux presets require it; the Windows
presets use the Visual Studio generator and only need MSBuild.

Verify the tools:

```powershell
# Windows, from a Visual Studio 2022 developer prompt
cl
ninja --version
cmake --version
```

```bash
# Linux
g++ --version
ninja --version
cmake --version
```

## 3. Windows development setup

1. Install **Visual Studio 2022** with the **Desktop development with C++**
   workload (MSVC, Windows 10/11 SDK, CMake).
2. Install **Qt 6.5 or newer**, MSVC 2022 64-bit kit, including **Widgets**.
3. Open a **Developer PowerShell for VS 2022** so the MSVC environment is set.
4. Point CMake at Qt through the environment. Presets never hardcode paths:

   ```powershell
   $env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
   ```

5. Confirm the presets are visible:

   ```powershell
   cmake --list-presets
   ```

The Windows presets use `Visual Studio 17 2022` with `architecture: "x64"`.
No Visual Studio installation path is written into the project. If you prefer
Ninja, configure manually with `-G Ninja` (see
[C++20 setup and verification](CPP20_SETUP.md)).

## 4. Linux development setup

1. Install a C++20 compiler, CMake, Ninja, and the Qt 6 Widgets development
   packages. On Debian or Ubuntu:

   ```bash
   sudo apt install build-essential cmake ninja-build qt6-base-dev
   ```

   Distributions that ship Qt older than 6.5 need a Qt-provided installation.

2. If Qt is not installed system-wide, export its prefix:

   ```bash
   export CMAKE_PREFIX_PATH=/opt/Qt/6.8.3/gcc_64
   ```

3. Confirm the tools and presets:

   ```bash
   g++ --version
   ninja --version
   cmake --list-presets
   ```

The Linux presets use the `Ninja` generator with `CMAKE_CXX_COMPILER=g++`.
The optional `linux-clang-*` presets use `clang++`. Compilers are selected by
name, not by an absolute path, so they are resolved from `PATH`. The Clang
presets were not executed in the environment that prepared this document;
validate them on a machine with Clang installed. To use Unix Makefiles,
configure manually; see [Linux toolchain setup](LINUX_TOOLCHAIN_SETUP.md).

## 5. Available configure presets

| Preset | Generator | Configuration | Binary directory |
| --- | --- | --- | --- |
| `windows-msvc-debug` | Visual Studio 17 2022 (x64) | Debug | `build/windows-msvc-debug` |
| `windows-msvc-release` | Visual Studio 17 2022 (x64) | Release | `build/windows-msvc-release` |
| `linux-gcc-debug` | Ninja | Debug | `build/linux-gcc-debug` |
| `linux-gcc-release` | Ninja | Release | `build/linux-gcc-release` |
| `linux-clang-debug` | Ninja | Debug | `build/linux-clang-debug` |
| `linux-clang-release` | Ninja | Release | `build/linux-clang-release` |

All configure presets inherit a hidden `base` preset that enables the
application, tests, warnings, and install rules, so every preset configures the
same project. `windows-base`, `linux-base`, and `linux-clang-base` hold the
platform- and compiler-specific generator settings.

## 6. Available build presets

| Build preset | Configure preset | Configuration |
| --- | --- | --- |
| `windows-msvc-debug` | `windows-msvc-debug` | Debug |
| `windows-msvc-release` | `windows-msvc-release` | Release |
| `linux-gcc-debug` | `linux-gcc-debug` | Debug |
| `linux-gcc-release` | `linux-gcc-release` | Release |
| `linux-clang-debug` | `linux-clang-debug` | Debug |
| `linux-clang-release` | `linux-clang-release` | Release |

Each build preset references its matching configure preset, so it always builds
the directory and configuration it names.

## 7. Available test presets

| Test preset | Configure preset | Configuration |
| --- | --- | --- |
| `windows-msvc-debug` | `windows-msvc-debug` | Debug |
| `windows-msvc-release` | `windows-msvc-release` | Release |
| `linux-gcc-debug` | `linux-gcc-debug` | Debug |
| `linux-gcc-release` | `linux-gcc-release` | Release |
| `linux-clang-debug` | `linux-clang-debug` | Debug |
| `linux-clang-release` | `linux-clang-release` | Release |

All test presets inherit a hidden `test-base` preset with
`output.outputOnFailure: true`, so failing tests print their output.

## 8. How to configure the project

Configure presets create the build directory and generate the build system:

```powershell
cmake --preset windows-msvc-debug
```

```bash
cmake --preset linux-gcc-debug
```

```bash
# Clang, only when clang++ is installed
cmake --preset linux-clang-debug
```

Presets do not include machine-specific paths. Supply Qt through
`CMAKE_PREFIX_PATH` in the environment (or with
`-DCMAKE_PREFIX_PATH=...` after the preset name):

```powershell
$env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
cmake --preset windows-msvc-debug
```

```bash
export CMAKE_PREFIX_PATH=/opt/Qt/6.8.3/gcc_64
cmake --preset linux-gcc-debug
```

To configure without the application (no Qt required), configure manually:

```powershell
cmake -S . -B build/toolchain -G Ninja -DKEYMIST_BUILD_APP=OFF
```

```bash
cmake -S . -B build/toolchain -G Ninja -DKEYMIST_BUILD_APP=OFF
```

A successful configure prints the selected toolchain and, when the application
is enabled, the Qt version:

```text
-- Keymist compiler: MSVC 19.44.35230.0 (C++20)
-- Found Qt 6.8.3 (Core, Gui, Widgets)
```

## 9. How to build Debug

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
```

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
```

```bash
# Clang, only when clang++ is installed
cmake --preset linux-clang-debug
cmake --build --preset linux-clang-debug
```

Artifacts include the `keymist` executable (when `KEYMIST_BUILD_APP=ON`), the
`keymist_cpp20_check` toolchain probe, and the module test executables
(`keymist_core_tests`, `keymist_commands_tests`, `keymist_media_tests`,
`keymist_project_tests`, `keymist_project_io_tests`,
`keymist_application_tests`, `keymist_app_tests`, plus conditionally
`keymist_configuration_tests` and `keymist_ui_tests` when the Qt application
targets are configured). On Windows they are under
`build/<preset>/bin/Debug/` or `bin/Release/` with `.exe`; on Ninja they sit
directly in `build/<preset>/bin/`.

The Visual Studio generator is multi-config, so outputs live in a
`Debug`/`Release` subdirectory. Ninja is single-config, so they sit directly in
`bin/`.

## 10. How to build Release

```powershell
cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release
```

```bash
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
```

```bash
# Clang, only when clang++ is installed
cmake --preset linux-clang-release
cmake --build --preset linux-clang-release
```

Debug and Release use separate build directories, so they can coexist and
switching configurations never requires reconfiguring or rebuilding the other.
MSVC Release uses `/O2` and `/MD`; GCC and Clang Release use `-O2` and no debug
information. Debug keeps `/Od`/`-O0`, symbols, and the Debug runtime. See
[Debug and Release configurations](BUILD_CONFIGURATIONS.md) for the full flag
tables and verification results.

## 11. How to execute tests

CTest is enabled only when `KEYMIST_BUILD_TESTS=ON` (the default). Run the test
presets:

```powershell
ctest --preset windows-msvc-debug
ctest --preset windows-msvc-release
```

```bash
ctest --preset linux-gcc-debug
ctest --preset linux-gcc-release
```

```bash
# Clang, only when clang++ is installed
ctest --preset linux-clang-debug
ctest --preset linux-clang-release
```

To run one area, a single test, or list every discovered test:

```powershell
ctest --preset windows-msvc-debug -R LoggingTests --output-on-failure
ctest --preset windows-msvc-debug -R "LifecycleTests.ShutdownIsIdempotent" --output-on-failure
ctest --preset windows-msvc-debug -N
```

GoogleTest discovery registers every `TEST` and `TEST_F` as its own CTest entry.
The suite contains the `cpp20_check` toolchain probe plus these groups:

| Test group | Covers |
| --- | --- |
| `cpp20_check` | C++20 language and standard library features. |
| `LogLevelTests`, `LogConfigTests` | Severity labels, level comparison, and configuration sanitization. |
| `LoggingTests` | Filtering, formatting, timestamps, source locations, file output, rotation, console output, and concurrent writes. |
| `ErrorTests` | Error construction, defaults, optional context, source location, and formatting. |
| `ResultTests` | Success, failure, `Result<void>`, move-only values, invalid access, and propagation. |
| `ErrorHandlerTests`, `ErrorReportingTests`, `ErrorExceptionTests` | Severity mapping, one-time reporting, and exception conversion. |
| `LifecycleTests` | States, transitions, startup order, failure handling, cleanup, and exit codes. |
| `Architecture boundaries` | The non-GoogleTest CTest entry `keymist_architecture_boundaries` checks the generated target-graph manifest: Qt is linked only by the presentation target/executable, `keymist_configuration` exposes no Qt compile interface, and no disallowed Keymist dependency edges exist. It runs with `KEYMIST_BUILD_APP=OFF` for the Qt-free targets that are configured. |

These suites link only the Qt-independent libraries (`keymist_core`,
`keymist_commands`, `keymist_media`, `keymist_project`, `keymist_project_io`,
`keymist_application`, and `keymist_lifecycle`), so they run without Qt. When Qt
6 is configured, additional headless `keymist_configuration_tests` (Qt Core) and
`keymist_ui_tests` (Qt Widgets with `QT_QPA_PLATFORM=offscreen`) run as well.
See [Unit testing](UNIT_TESTING.md) for the full infrastructure and target
scoping.

In the current refactoring environment the cached build directories used
`KEYMIST_BUILD_APP=OFF` because no usable Qt 6 kit was installed, so the Debug
and Release runs verified the Qt-free suites and the architecture check but not
the Qt-dependent targets.

The same presets run automatically on Windows and Linux for every push and pull
request; see [GitHub Actions CI](GITHUB_ACTIONS.md).

## 12. How to clean build directories

Remove generated files for one configuration:

```powershell
cmake --build --preset windows-msvc-debug --target clean
```

Remove the directory entirely (required after changing compilers or Qt kits):

```powershell
Remove-Item -Recurse -Force build/windows-msvc-debug
```

```bash
rm -rf build/linux-gcc-debug
```

```bash
# Remove a Clang build directory as well
rm -rf build/linux-clang-debug
```

Remove every configuration at once:

```powershell
Remove-Item -Recurse -Force build
```

```bash
rm -rf build
```

Never delete or commit `build/` contents as a source change; `build/` is already
listed in `.gitignore`.

## 13. How to add a new module

The implemented modules are `core`, `commands`, `media`, `project`,
`project_io`, `application` (Qt-independent services plus the settings contract
and draft), `app` (Qt-independent `keymist_lifecycle`; and `keymist_configuration`
plus the `keymist` executable only when `KEYMIST_BUILD_APP=ON`), and `ui`
(`keymist_ui`, built only with the Qt application). `timeline`, `effects`, and
`audio` remain reserved until they contain real code, so no empty targets exist.

To add a module:

1. Create the directory and its sources, for example
   `src/media/` with `MediaProbe.cpp` and `MediaProbe.h`.
2. Add `src/media/CMakeLists.txt`:

   ```cmake
   add_library(keymist_media STATIC
       MediaProbe.cpp
       MediaProbe.h
   )

   target_link_libraries(keymist_media PUBLIC
       keymist_compile_options
       keymist_core
   )
   ```

   Link `keymist_compile_options` so the target inherits C++20 and the shared
   warning settings. Use `PUBLIC`/`INTERFACE` for anything consumers need.

3. Register the directory in `src/CMakeLists.txt`:

   ```cmake
   add_subdirectory(media)
   ```

4. Link it from the consumers, for example in `src/app/CMakeLists.txt`:

   ```cmake
   target_link_libraries(keymist PRIVATE
       keymist_compile_options
       keymist_media
       Qt6::Widgets
   )
   ```

5. Add GoogleTest files under `tests/<module>/`, link
   `GTest::gtest_main` and `keymist_test_support`, and register the executable
   with `gtest_discover_tests()`. Link `keymist_compile_options` there too. See
   [Unit testing](UNIT_TESTING.md) for a complete example.

6. Keep dependency scope deliberate: use `PRIVATE` for implementation-only
   dependencies, and only use `PUBLIC`/`INTERFACE` for headers or interface
   requirements that consumers must inherit. Qt Widgets may appear only in
   `keymist_ui` and the `keymist` executable; Qt Core is a `PRIVATE` dependency
   of `keymist_configuration`; every non-presentation library must stay free of
   Qt. If a module is added to or changes the production target graph, update
   the target list and allowed edges in `cmake/ArchitectureChecks.cmake` and
   `cmake/CheckArchitecture.cmake`, then run the
   `keymist_architecture_boundaries` test. The check reads CMake target
   properties, so it catches transitive or accidentally public dependencies
   without scanning source text.

No change to the root `CMakeLists.txt` is needed for a new module: `src/` and
`tests/` are already added conditionally, and new subdirectories are picked up
from them. Re-run the configure step after adding a directory so CMake
regenerates.

## 14. How to add a new dependency

Dependency discovery belongs in `cmake/Dependencies.cmake`, never inside target
definitions. Version pins live there too, so a version is declared once. The full
policy, including the dependency registry and license status, is in
[Dependency management](DEPENDENCY_MANAGEMENT.md).

1. Search only when a target needs the dependency, so optional components stay
   configurable:

   ```cmake
   if(KEYMIST_ENABLE_MEDIA)
       find_package(FFmpeg 6 REQUIRED COMPONENTS avformat avcodec)
   endif()
   ```

2. Prefer imported targets over variables. Link the target and let it carry its
   include directories, definitions, and libraries:

   ```cmake
   target_link_libraries(keymist_media PRIVATE FFmpeg::avformat)
   ```

3. Never add global `include_directories()` or `link_directories()`. They leak
   into unrelated targets and hide missing dependencies.

4. Production dependencies must be installed locally; do not download them and
   do not use `FetchContent` for them. Developers install dependencies locally
   and point CMake at them with `CMAKE_PREFIX_PATH`.

   The one exception is the test-only GoogleTest dependency. It is resolved in
   `cmake/TestDependencies.cmake`, which is included only from
   `tests/CMakeLists.txt`. It prefers a local installation and otherwise fetches
   the pinned tag declared in `cmake/Dependencies.cmake` with `FetchContent`. Set
   `-DKEYMIST_FETCH_GOOGLETEST=OFF` to require a local copy. Production targets
   never see this dependency.

5. Write an actionable error when a required dependency is missing. Follow the
   Qt pattern in `cmake/Dependencies.cmake`:

   ```cmake
   find_package(FFmpeg 6 QUIET COMPONENTS avformat)
   if(NOT FFmpeg_FOUND)
       message(FATAL_ERROR
           "FFmpeg 6 or newer is required to build the media module. "
           "Install it with your package manager or set CMAKE_PREFIX_PATH.")
   endif()
   ```

FFmpeg is not integrated in 0.1.0. `cmake/Dependencies.cmake` contains a note
describing how it should be discovered when that work begins.

## 15. Common configuration errors and solutions

| Message | Cause | Solution |
| --- | --- | --- |
| `Qt 6.5 or newer is required ... but it was not found` | Qt is missing or not on the search path | Set `CMAKE_PREFIX_PATH` to the Qt kit, or configure with `-DKEYMIST_BUILD_APP=OFF`. |
| `Could not find a package configuration file provided by "Qt6"` | Same as above; CMake found no Qt config file | Check the kit path and that it matches the compiler (MSVC kit for MSVC, GCC kit for GCC). |
| `Unsupported C++ compiler '<id>'` | The compiler is not MSVC, GCC, or Clang | Select a supported compiler with `CMAKE_CXX_COMPILER`. |
| `Unsupported <compiler> version <version>` | The compiler is older than the C++20 minimum | Upgrade the compiler; the project does not fall back to C++17. |
| `No CMAKE_CXX_COMPILER could be found` (Windows) | Not running from a developer prompt, or no MSVC workload | Open a Developer PowerShell for VS 2022 or install the C++ workload. |
| `CMAKE_CXX_COMPILER not set, after EnableLanguage` | The compiler named in the preset is not on `PATH` | Install GCC/Ninja or configure with a different `-DCMAKE_CXX_COMPILER`. |
| CMake picks a different compiler than expected | The build directory was configured earlier | Delete the build directory and reconfigure; the compiler is cached. |
| `CMAKE_BUILD_TYPE` appears ignored | A multi-config generator is in use | Pass `--config Debug`/`--config Release`, or use the provided presets. |
| `compile_commands.json` is missing | The Visual Studio generator does not support it | Configure with `-G Ninja` if you need compile commands. |
| Tests do not run | The directory was configured with `KEYMIST_BUILD_TESTS=OFF` | Reconfigure with `-DKEYMIST_BUILD_TESTS=ON` and rebuild. |
| GoogleTest cannot be fetched | No network access and no local GoogleTest | Install GoogleTest and set `CMAKE_PREFIX_PATH`, or configure with `-DKEYMIST_FETCH_GOOGLETEST=OFF` after installing it locally. |
| `GoogleTest 1.14 or newer was not found` | Fetching is disabled and no suitable local copy exists | Install GoogleTest 1.14+, point `CMAKE_PREFIX_PATH` at it, or set `-DKEYMIST_FETCH_GOOGLETEST=ON`. |
| `cmake --preset <name>` reports an unknown preset | The preset name is misspelled or the file is missing | Run `cmake --list-presets`, `--list-presets=build`, or `--list-presets=test`. |
| Application exits immediately on Windows | Qt DLLs are not on `PATH` | Add the Qt `bin` directory to `PATH` or run `windeployqt`. |
| `--preset` is not recognized at all | CMake is older than 3.20 | Upgrade to CMake 3.21 or newer. |

For C++20-specific diagnostics, see
[C++20 setup and verification](CPP20_SETUP.md).

## Build options

Options are declared in the root `CMakeLists.txt` and documented in their cache
help strings.

| Option | Default | Effect |
| --- | --- | --- |
| `KEYMIST_BUILD_APP` | `ON` | Builds the Qt 6 Widgets application. `OFF` skips Qt entirely. |
| `KEYMIST_BUILD_TESTS` | `BUILD_TESTING` (ON) | Builds `tests/`, configures GoogleTest, and enables CTest. `OFF` leaves the application build intact and skips GoogleTest entirely. |
| `KEYMIST_FETCH_GOOGLETEST` | `ON` | Fetches the pinned GoogleTest `v1.14.0` release when no local installation is found. Set to `OFF` to require a local GoogleTest. Ignored when tests are disabled. |
| `KEYMIST_ENABLE_WARNINGS` | `ON` | Adds `/W4` (MSVC) or `-Wall -Wextra -Wpedantic` (GCC/Clang). Conformance flags are unaffected. |
| `KEYMIST_ENABLE_INSTALL` | `ON` | Generates install rules for the application executable. |
| `KEYMIST_ENABLE_ASAN` | `OFF` | Adds AddressSanitizer for GCC/Clang development builds. Requires a single-config, non-Release build. |
| `KEYMIST_ENABLE_UBSAN` | `OFF` | Adds UndefinedBehaviorSanitizer for GCC/Clang development builds. Can be combined with ASan. |
| `KEYMIST_ENABLE_DEBUG_DIAGNOSTICS` | `OFF` | Adds Debug-only compiler diagnostics and frame pointers. Release output is unchanged. |

Override an option after the preset name:

```powershell
cmake --preset windows-msvc-debug -DKEYMIST_BUILD_TESTS=OFF
```

## CMake layout

```text
CMakeLists.txt              Project, options, C++20, subdirectories, architecture checks
CMakePresets.json           Configure, build, and test presets
cmake/
├── ArchitectureChecks.cmake    Generates target dependency manifest and registers CTest check
├── CheckArchitecture.cmake     CTest script validating Qt/layer boundaries from the manifest
├── CompilerOptions.cmake       Compiler validation, flags, sanitizers
├── PlatformConfig.cmake        Runtime, build type, artifact layout
├── Dependencies.cmake          Version pins, Threads, Qt discovery, future FFmpeg discovery
└── TestDependencies.cmake      Test-only GoogleTest discovery and fetching
src/
├── CMakeLists.txt              Adds implemented module targets; Qt targets only when KEYMIST_BUILD_APP=ON
├── core/CMakeLists.txt         keymist_core library, logging, errors, threads
├── commands/CMakeLists.txt     keymist_commands library (Qt-free)
├── media/CMakeLists.txt        keymist_media library (Qt-free)
├── project/CMakeLists.txt      keymist_project library (Qt-free)
├── project_io/CMakeLists.txt   keymist_project_io library (Qt-free)
├── application/CMakeLists.txt  keymist_application library (Qt-free)
├── app/CMakeLists.txt          keymist_lifecycle library, Qt executable, install rule
├── app/configuration/CMakeLists.txt  keymist_configuration adapter (Qt Core private)
└── ui/CMakeLists.txt           keymist_ui library, Qt Widgets, AUTOMOC/AUTOUIC
tests/
├── CMakeLists.txt              Configures GoogleTest and test subdirectories
├── support/                    TemporaryDirectory and shared test helpers
├── cpp20/                      C++20 verification check
├── core/                       Core GoogleTest suites
├── commands/                   Command GoogleTest suites
├── media/                      Media/probing GoogleTest suites
├── project/                    Project/timeline model GoogleTest suites
├── project_io/                 Project-file GoogleTest suites
├── application/                Application services/settings-workflow suites (Qt-free)
└── app/                        Lifecycle (Qt-free), configuration adapter (Qt Core), UI (Qt Widgets)
```

The root file stays declarative: options, the language standard,
`add_subdirectory()` calls, and inclusion of `ArchitectureChecks`. Compiler,
platform, dependency, and architecture-check logic lives in `cmake/` so future
modules reuse it instead of duplicating flags.

Qt code generation (`AUTOMOC`, `AUTOUIC`, `AUTORCC`) is scoped to Qt targets:
`src/ui/CMakeLists.txt` enables `AUTOMOC`/`AUTOUIC`, and `src/app/CMakeLists.txt`
enables them only inside its `if(KEYMIST_BUILD_APP)` block around the
`keymist` executable. Every Qt-free target can be configured and tested with
`KEYMIST_BUILD_APP=OFF`. `Qt6::Widgets` is public only on `keymist_ui` (whose
public headers derive from Qt widget types) and linked privately by the
executable; no lower layer links Qt. Qt automation stays per target rather than
global so Qt never leaks into the Qt-free libraries.
