# Building Keymist

This is the developer onboarding guide for building, testing, and troubleshooting
Keymist on Windows and Linux. It reflects the repository's actual CMake
configuration and presets.

For coding conventions, see [CODING_STANDARDS.md](CODING_STANDARDS.md). For
deeper, topic-specific material, see the [documentation map](#12-documentation-map)
at the end.

## 1. Project overview

Keymist is an independent, cross-platform desktop video editor. Version 0.1.0 is
a pre-alpha foundation: it builds a minimal Qt 6 Widgets application plus the
core, media, project, and project-file libraries. There is **no** editing,
playback, timeline UI, effects, or rendering functionality yet, and FFmpeg is
**not** integrated. In-memory projects can be saved, reopened, and validated as
UTF-8 JSON.

| Item | Value |
| --- | --- |
| Language standard | **C++20** (mandatory; no fallback to older standards) |
| Build system | **CMake 3.21+** with `CMakePresets.json` (schema version 3) |
| UI framework | **Qt 6 Widgets** (Qt 6.5 minimum; 6.8 LTS recommended) |
| Windows compiler | **MSVC** 19.30+ (Visual Studio 2022) |
| Linux compiler | **GCC 11+**; **Clang 14+** is an optional compatibility target |
| Testing | **GoogleTest** 1.14+ (pinned to `v1.14.0`) with **CTest** |
| Target platforms | Windows (x64) and Linux |

Support status of the toolchain combinations:

| Platform | Compiler | Status |
| --- | --- | --- |
| Windows | MSVC | Configured, built, and tested |
| Linux | GCC | Configured and run in CI; not verified on a local Linux machine in this preparation environment |
| Linux | Clang | Optional and informational; not required |

Do not assume a platform works because it is documented. The CI workflow in
`.github/workflows/ci.yml` is the cross-platform check; see
[section 10](#10-github-actions).

## 2. Prerequisites

### Windows

- Windows 10 or 11 (x64).
- **Visual Studio 2022** with the **Desktop development with C++** workload
  (MSVC compiler and a Windows 10/11 SDK).
- **CMake 3.21 or newer**.
- **Qt 6.5 or newer**, MSVC 2022 64-bit kit, with the **Widgets** module.
- **Git**.
- Ninja is optional; the Windows presets use the Visual Studio generator.

Verify the tools from a **Developer PowerShell for VS 2022**:

```powershell
cmake --version
git --version
cl
```

`cl` prints the MSVC compiler banner only when the developer environment is
initialized. If `cl` is not recognized, open a Developer PowerShell instead of a
plain terminal.

Install Qt with the official Qt Online Installer, selecting the **MSVC 2022
64-bit** kit. Do not select a MinGW kit: the Qt kit must match the compiler.
Record the kit path, for example `C:/Qt/6.8.3/msvc2022_64`, and point CMake at it
before configuring (see [section 5](#5-windows-build-instructions)). Component
IDs and SDK checks are in
[docs/development/MSVC_WINDOWS_SETUP.md](docs/development/MSVC_WINDOWS_SETUP.md).

### Linux

- A C++20 compiler: **GCC 11+** (primary) or **Clang 14+** (optional).
- **CMake 3.21 or newer**.
- **Ninja** (used by the Linux presets).
- **Qt 6.5+ development packages**, including the Widgets module.
- **Git**.
- Standard build tools (`make` is not required when using Ninja, but the
  `build-essential` meta-package provides the usual basics).

On Debian or Ubuntu:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev git
```

Verify:

```bash
g++ --version
cmake --version
ninja --version
```

Keymist links only **Qt Core, Gui, and Widgets**. No other Qt modules are needed.
If the distribution Qt is older than 6.5, install a newer Qt with the official
Qt Online Installer and point `CMAKE_PREFIX_PATH` at its `gcc_64` directory.
Distribution-specific packages and Clang setup are in
[docs/development/LINUX_TOOLCHAIN_SETUP.md](docs/development/LINUX_TOOLCHAIN_SETUP.md).

### Hardware guidance

Keymist targets low- and mid-range computers, and there is **no enforced minimum
hardware requirement** to build it. Practical guidance:

- A modern x64 CPU and at least **8 GB of RAM** is a comfortable development
  baseline. Debug builds of a Qt application use noticeably more memory than
  Release builds.
- Qt and its build trees occupy **several gigabytes** of disk. Keep the Qt
  installation and the `build/` directory on a drive with free space.
- On a low-memory machine, limit build parallelism (see
  [section 11](#11-troubleshooting)) instead of building with all cores.

This is development guidance. It is not the eventual end-user system
requirement, which has not been defined.

## 3. Repository structure

Only the directories that exist are listed.

```text
.
├── CMakeLists.txt          Root build definition (C++20, options, subdirectories)
├── CMakePresets.json       Configure, build, and test presets
├── BUILDING.md             This guide
├── CODING_STANDARDS.md     Coding conventions
├── CONTRIBUTING.md         Contribution and review process
├── cmake/                  Reusable CMake modules (compiler, platform, dependencies)
├── src/                    Source code, one directory per module
│   ├── core/               keymist_core: Qt-independent logging and error handling
│   ├── app/                keymist_lifecycle library and the keymist executable
│   ├── ui/                 keymist_ui: Qt 6 Widgets interface
│   ├── media/              keymist_media: Qt-free media source and metadata model
│   ├── project/            keymist_project: Qt-free in-memory project data model
│   ├── project_io/         keymist_project_io: Qt-free JSON project save/load
│   ├── timeline/           Planned: timeline model and editing (no code yet)
│   ├── audio/              Planned: audio processing (no code yet)
│   └── effects/            Planned: effects (no code yet)
├── tests/                  Automated tests
│   ├── support/            Shared test helpers (TemporaryDirectory, TestHelpers)
│   ├── cpp20/              Standalone C++20 toolchain probe
│   ├── core/               GoogleTest suites for keymist_core
│   ├── media/              GoogleTest suites for keymist_media
│   ├── project/            GoogleTest suites for the project data model
│   ├── project_io/         GoogleTest suites for project files and media paths
│   └── app/                GoogleTest suites for the lifecycle and application settings
├── resources/              Qt resources (about.txt, resources.qrc; asset dirs reserved)
├── licenses/third_party/   Third-party license texts
├── tools/development/      Development-only tooling (currently empty)
└── docs/                   Architecture, development, and decision documentation
```

Directories marked **Planned** contain only a `.gitkeep` and are not part of the
build. Do not add code to them until they have real implementation work. The
media directory now contains the `keymist_media` model and is part of the build.
The module boundaries and dependency rules are in
[docs/architecture/PROJECT_STRUCTURE.md](docs/architecture/PROJECT_STRUCTURE.md).

## 4. CMake presets

Keymist ships presets for every supported configuration. Each preset configures
and builds in its own directory under `build/`, so Debug and Release never
overwrite each other.

List the available presets:

```bash
cmake --list-presets
cmake --list-presets=build
cmake --list-presets=test
```

Configure presets:

| Preset | Platform | Generator | Compiler | Build type |
| --- | --- | --- | --- | --- |
| `windows-msvc-debug` | Windows | Visual Studio 17 2022 (x64) | MSVC | Debug |
| `windows-msvc-release` | Windows | Visual Studio 17 2022 (x64) | MSVC | Release |
| `linux-gcc-debug` | Linux | Ninja | `g++` | Debug |
| `linux-gcc-release` | Linux | Ninja | `g++` | Release |
| `linux-clang-debug` | Linux | Ninja | `clang++` | Debug |
| `linux-clang-release` | Linux | Ninja | `clang++` | Release |

Build presets and test presets use the same six names. The Windows generator is
multi-configuration, so the configuration is chosen by the build and test
presets (`Debug` or `Release`). The Linux generator is single-configuration, so
the build type is fixed at configure time by the preset.

All presets inherit a hidden `base` preset that sets `KEYMIST_BUILD_APP=ON`,
`KEYMIST_BUILD_TESTS=ON`, `KEYMIST_ENABLE_WARNINGS=ON`, and
`KEYMIST_ENABLE_INSTALL=ON`.

Build options can be overridden on the configure command, for example
`cmake --preset windows-msvc-debug -DKEYMIST_BUILD_TESTS=OFF`. The full option
list is in [docs/development/CMAKE_SETUP.md](docs/development/CMAKE_SETUP.md).

## 5. Windows build instructions

Run these commands from a **Developer PowerShell for VS 2022**.

1. **Clone the repository** (or open your existing checkout):

   ```powershell
   git clone <repository-url> keymist
   cd keymist
   ```

2. **Point CMake at your Qt kit.** Qt is never hardcoded; set the path for your
   own installation:

   ```powershell
   $env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
   ```

3. **Verify the compiler** is available:

   ```powershell
   cl
   ```

4. **Configure** with a preset. The configure output should print
   `Found Qt 6.8.3 (Core, Gui, Widgets)`:

   ```powershell
   cmake --preset windows-msvc-debug
   ```

5. **Build** the application and the test targets:

   ```powershell
   cmake --build --preset windows-msvc-debug
   ```

6. **Run the tests** (see [section 8](#8-testing)):

   ```powershell
   ctest --preset windows-msvc-debug
   ```

7. **Run the application**:

   ```powershell
   .\build\windows-msvc-debug\bin\Debug\keymist.exe
   ```

For Release, replace `windows-msvc-debug` with `windows-msvc-release`. The
executable is then at `build\windows-msvc-release\bin\Release\keymist.exe`.

Qt DLLs are not copied next to the executable. For a local run, either add the
Qt `bin` directory to `PATH`, or create a deployable folder with `windeployqt`
from the same kit:

```powershell
C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe `
    --release --no-translations `
    .\build\windows-msvc-release\bin\Release\keymist.exe
```

Packaging and installers are out of scope for 0.1.0.

## 6. Linux build instructions

1. **Clone the repository**:

   ```bash
   git clone <repository-url> keymist
   cd keymist
   ```

2. **Install the system packages** (Debian/Ubuntu example):

   ```bash
   sudo apt update
   sudo apt install build-essential cmake ninja-build qt6-base-dev git
   ```

3. **Verify the compiler and CMake**:

   ```bash
   g++ --version
   cmake --version
   ```

4. **Point CMake at Qt** only if it is not found system-wide:

   ```bash
   export CMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/gcc_64"
   ```

5. **Configure**, **build**, **test**, and **run**:

   ```bash
   cmake --preset linux-gcc-debug
   cmake --build --preset linux-gcc-debug
   ctest --preset linux-gcc-debug
   ./build/linux-gcc-debug/bin/keymist
   ```

For Release, use `linux-gcc-release`. For the optional Clang build, use
`linux-clang-debug` / `linux-clang-release` when `clang++` is installed.

The Linux presets use Ninja and a single build type, so the configuration is
chosen at configure time by the preset rather than on the build command.

## 7. Build configurations

Keymist uses **Debug** and **Release**. Both use C++20, Qt 6 Widgets, and the
same target-based warning and conformance settings.

| Aspect | Debug | Release |
| --- | --- | --- |
| Optimization | Disabled (`/Od`, `-O0`) | Optimized (`/O2`, `-O2`) |
| Debug symbols | Full (`/Zi` + PDB, `-g`) | None by default |
| `NDEBUG` | Not defined | Defined |
| Runtime library (MSVC) | `/MDd` | `/MD` |
| Intended use | Development and debugging | Normal use, performance, distribution |

Use **Debug** for breakpoints, full stack traces, and new code. Use **Release**
for realistic performance and `NDEBUG` behavior. The full flag tables are in
[docs/development/BUILD_CONFIGURATIONS.md](docs/development/BUILD_CONFIGURATIONS.md).

GCC and Clang Release uses `-O2` (the project replaces CMake's default `-O3`).
MSVC uses its standard `/O2` Release optimization. Link-time optimization is not
enabled.

## 8. Testing

Tests are GoogleTest suites registered with CTest through discovery, plus a
standalone C++20 toolchain probe (`cpp20_check`). Every `TEST` and `TEST_F`
becomes its own CTest entry.

- Tests are built when `KEYMIST_BUILD_TESTS=ON` (the default in every preset).
- Tests are **not** required for a normal application build. Configure with
  `-DKEYMIST_BUILD_TESTS=OFF` and GoogleTest is never fetched or linked.
- The core and lifecycle suites are Qt-independent and headless: they do not
  create a window or need a display.
- The media, project, and project-file suites are Qt-independent and use only
  in-memory values and temporary directories. Project-file tests never open real
  media.
- The configuration suite links Qt Core for `QSettings` but is also headless; it
  does not create a `QApplication` or a window. It is built only when
  `KEYMIST_BUILD_APP=ON`.

Run all tests:

```powershell
ctest --preset windows-msvc-debug
```

```bash
ctest --preset linux-gcc-debug
```

Run a specific suite or test (CTest matches `-R` as a regular expression):

```powershell
ctest --preset windows-msvc-debug -R LoggingTests --output-on-failure
ctest --preset windows-msvc-debug -R "LifecycleTests.ShutdownIsIdempotent" --output-on-failure
```

List the discovered tests without running them:

```powershell
ctest --preset windows-msvc-debug -N
```

`--output-on-failure` (also set by the test presets) prints the output of failing
tests. The full test documentation is in
[docs/development/UNIT_TESTING.md](docs/development/UNIT_TESTING.md).

## 9. Dependency management

Keymist keeps its dependency handling small:

- **Qt 6** is an **externally installed** dependency, discovered with
  `find_package(Qt6 6.5 COMPONENTS Core Gui Widgets)`. It is never downloaded or
  rebuilt by the build. Point `CMAKE_PREFIX_PATH` at your kit.
- **GoogleTest** is **test-only**. It is resolved with `find_package(GTest 1.14)`
  when installed, otherwise fetched with `FetchContent` from the pinned tag
  `v1.14.0`. A normal application build never downloads it.
- **Threads** comes from the platform toolchain via `find_package(Threads)`.
- Version pins live in one place: `cmake/Dependencies.cmake`.

Offline and pinned-fetch options:

```powershell
# Require a locally installed GoogleTest instead of fetching it.
cmake --preset windows-msvc-debug -DKEYMIST_FETCH_GOOGLETEST=OFF

# Reuse already-downloaded sources without any network access.
cmake --preset windows-msvc-debug -DFETCHCONTENT_FULLY_DISCONNECTED=ON
```

Build without Qt (tests and the C++20 probe only):

```powershell
cmake --preset windows-msvc-debug -DKEYMIST_BUILD_APP=OFF
```

See [docs/development/DEPENDENCY_MANAGEMENT.md](docs/development/DEPENDENCY_MANAGEMENT.md)
for the full strategy, [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for
licenses and notices, and
[docs/development/LICENSE_AUDIT.md](docs/development/LICENSE_AUDIT.md) for the
licensing analysis. Adding a dependency also requires following
[docs/development/LICENSING_POLICY.md](docs/development/LICENSING_POLICY.md).

## 10. GitHub Actions

The CI workflow is `.github/workflows/ci.yml`. It configures, builds, and tests
the project with the same presets a developer uses, and it is the cross-platform
verification mechanism for Linux, which is not always available locally.

| Job | Runner | Compiler | Configurations |
| --- | --- | --- | --- |
| Required build matrix | `windows-2022` | MSVC | Debug, Release |
| Required build matrix | `ubuntu-24.04` | GCC | Debug, Release |
| Informational | `ubuntu-24.04` | Clang | Debug (allowed to fail) |

CI installs Qt 6.8.3 from the official Qt distribution, runs `ctest --preset`
for each combination, and is triggered by pushes and pull requests targeting
`main`, plus manual runs. Workflow results appear under the repository's
**Actions** tab. The full description is in
[docs/development/GITHUB_ACTIONS.md](docs/development/GITHUB_ACTIONS.md).

**Do not assume CI is passing.** Check the actual run on GitHub. The workflow is
configured in the repository, but a given commit's result is only known once the
run completes.

## 11. Troubleshooting

| Symptom | Cause | Solution |
| --- | --- | --- |
| `Qt 6.5 or newer is required ... but it was not found` | Qt is missing or not on the search path | Set `CMAKE_PREFIX_PATH` to your Qt kit and reconfigure. |
| `Missing components: Core, Gui, Widgets` | Incomplete Qt installation | Install the full Qt base development package or a complete Qt kit. |
| `Could not find a package configuration file provided by "Qt6"` | CMake found no Qt config file | Check the kit path, and make sure the kit matches the compiler (MSVC kit for MSVC, GCC kit for GCC). |
| `No CMAKE_CXX_COMPILER could be found` (Windows) | Not running from a developer prompt | Open a Developer PowerShell for VS 2022, or install the C++ workload. |
| `cl` is not recognized | The MSVC environment is not initialized | Use a Developer PowerShell, not a plain terminal. |
| `g++: command not found` | No compiler installed | Install `build-essential` (or `gcc-c++`). |
| `cmake --preset <name>` reports an unknown preset | The preset name is misspelled | Run `cmake --list-presets` and use an exact name. |
| `--preset` is not recognized at all | CMake is older than 3.20 | Upgrade to CMake 3.21 or newer. |
| `GoogleTest 1.14 or newer was not found, and automatic fetching is disabled` | `KEYMIST_FETCH_GOOGLETEST=OFF` with no local GoogleTest | Install GoogleTest and set `CMAKE_PREFIX_PATH`, or configure with `-DKEYMIST_FETCH_GOOGLETEST=ON`. |
| Configure hangs or fails while fetching GoogleTest | No network access | Install GoogleTest locally and use `-DKEYMIST_FETCH_GOOGLETEST=OFF`, or pre-populate the sources and use `-DFETCHCONTENT_FULLY_DISCONNECTED=ON`. |
| The build runs out of memory | Too many parallel compiler jobs | Limit parallelism: `cmake --build --preset windows-msvc-debug --parallel 2`. |
| `CMAKE_BUILD_TYPE` appears ignored | A multi-config generator is in use | Pass the configuration through the build preset, or use the provided presets. |
| CTest reports failures | A test failed | Rerun with `--output-on-failure` and use `-R <suite>` to isolate it. |
| The application exits immediately (Windows) | Qt DLLs are not on `PATH` | Add the Qt `bin` directory to `PATH`, or run `windeployqt`. |
| The window does not appear (Linux) | No display server | Run on a desktop session; headless sessions cannot show the window. |

For the full MSVC, Qt, and Linux diagnostics, see
[docs/development/MSVC_WINDOWS_SETUP.md](docs/development/MSVC_WINDOWS_SETUP.md),
[docs/development/QT6_SETUP.md](docs/development/QT6_SETUP.md), and
[docs/development/LINUX_TOOLCHAIN_SETUP.md](docs/development/LINUX_TOOLCHAIN_SETUP.md).

## 12. Clean builds

Each preset has its own directory under `build/`. To start fresh, remove only
that generated directory and configure again. Never delete source files, project
assets, or unrelated directories.

```powershell
Remove-Item -Recurse -Force build/windows-msvc-debug
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
```

```bash
rm -rf build/linux-gcc-debug
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
```

`build/` is ignored by Git; never commit it. A clean rebuild is the right fix
after changing compilers, Qt kits, or the toolchain, because those are cached at
configure time.

## 13. Documentation map

- Build system, presets, options: [docs/development/CMAKE_SETUP.md](docs/development/CMAKE_SETUP.md)
- Debug and Release flags: [docs/development/BUILD_CONFIGURATIONS.md](docs/development/BUILD_CONFIGURATIONS.md)
- Tests and GoogleTest: [docs/development/UNIT_TESTING.md](docs/development/UNIT_TESTING.md)
- Dependencies and versions: [docs/development/DEPENDENCY_MANAGEMENT.md](docs/development/DEPENDENCY_MANAGEMENT.md)
- Licensing: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), [docs/development/LICENSE_AUDIT.md](docs/development/LICENSE_AUDIT.md), [docs/development/LICENSING_POLICY.md](docs/development/LICENSING_POLICY.md)
- CI: [docs/development/GITHUB_ACTIONS.md](docs/development/GITHUB_ACTIONS.md)
- Qt setup: [docs/development/QT6_SETUP.md](docs/development/QT6_SETUP.md)
- Windows toolchain: [docs/development/MSVC_WINDOWS_SETUP.md](docs/development/MSVC_WINDOWS_SETUP.md)
- Linux toolchain: [docs/development/LINUX_TOOLCHAIN_SETUP.md](docs/development/LINUX_TOOLCHAIN_SETUP.md)
- C++20 setup: [docs/development/CPP20_SETUP.md](docs/development/CPP20_SETUP.md)
- Architecture: [docs/architecture/overview.md](docs/architecture/overview.md), [docs/architecture/PROJECT_STRUCTURE.md](docs/architecture/PROJECT_STRUCTURE.md)
- Application settings: [docs/architecture/APPLICATION_CONFIGURATION.md](docs/architecture/APPLICATION_CONFIGURATION.md)
- Coding conventions: [CODING_STANDARDS.md](CODING_STANDARDS.md)
