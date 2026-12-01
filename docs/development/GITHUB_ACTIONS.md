# GitHub Actions CI

Keymist runs its continuous integration on GitHub Actions. Every push to the
main development branch and every pull request that targets it is configured,
built, and tested on Windows and Linux in Debug and Release. The pipeline uses
the project's existing CMake presets, so CI and local development exercise the
same configuration.

This document describes the implemented workflow. For the build system it
drives, see [CMake setup](CMAKE_SETUP.md) and [Unit testing](UNIT_TESTING.md).
For the toolchains it uses, see [MSVC Windows setup](MSVC_WINDOWS_SETUP.md),
[Linux toolchain setup](LINUX_TOOLCHAIN_SETUP.md), and
[Qt 6 Widgets setup](QT6_SETUP.md).

## 1. CI architecture

One workflow file defines the pipeline:

```text
.github/workflows/ci.yml
```

It contains two jobs:

| Job | Purpose | Blocking |
| --- | --- | --- |
| `build` | Required matrix: Windows MSVC and Linux GCC, each in Debug and Release. | Yes |
| `linux-clang` | Informational Linux Clang Debug compatibility check. | No (`continue-on-error`) |

The `build` job uses a build matrix. Each matrix entry names the runner, the
CMake preset, and the Qt architecture, so a single sequence of steps configures,
builds, and tests every required combination. Adding a platform or configuration
is a matter of adding a matrix entry and, if needed, a preset.

Both jobs configure with the project's presets, build the application and the
test targets, and run the suite with CTest. The application is never launched
during CI; only the build and the headless tests run.

## 2. Workflow file location

```text
.github/
└── workflows/
    └── ci.yml
```

GitHub reads every `*.yml` file in `.github/workflows/`. Keymist keeps a single
workflow because there is one CI purpose: build and test. Separate workflows for
deployment or release publishing are intentionally out of scope for this task.

## 3. Workflow triggers

```yaml
on:
  push:
    branches:
      - main
  pull_request:
    branches:
      - main
  workflow_dispatch:
```

- **Push to `main`** validates every change that lands on the main development
  branch. Pushes to other branches do not run CI on their own; they are covered
  by the pull request that targets `main`.
- **Pull request targeting `main`** validates the change before it is merged.
- **`workflow_dispatch`** allows a maintainer to start a run by hand from the
  repository's **Actions** tab. This is useful for re-running CI on a branch
  without pushing a new commit.

Duplicate and outdated runs are avoided with a concurrency group:

```yaml
concurrency:
  group: ${{ github.workflow }}-${{ github.ref }}
  cancel-in-progress: true
```

The group is keyed by the branch or pull request ref, so a new push cancels the
run that is still building the previous commit on the same ref. Runs on
different branches proceed independently.

## 4. Windows build environment

| Item | Value |
| --- | --- |
| Runner | `windows-2022` |
| Generator | `Visual Studio 17 2022`, `x64` (from the `windows-base` preset) |
| Compiler | MSVC (Visual Studio 2022 C++ toolset) |
| Qt | `win64_msvc2022_64`, version `6.8.3` |
| Configurations | Debug and Release |

The Windows preset selects the Visual Studio generator, so the MSVC toolchain
and the Windows SDK are found automatically; no developer prompt setup is
needed. Because the generator is multi-configuration, the build and test presets
pass the configuration (`Debug` or `Release`) to CMake.

The Qt kit is the MSVC x64 build of Qt. A MinGW Qt build is never used with
MSVC; the compiler and the Qt kit must match, or linking fails.

## 5. Linux build environment

| Item | Value |
| --- | --- |
| Runner | `ubuntu-24.04` |
| Generator | `Ninja` (from the `linux-base` preset) |
| Compiler | GCC (`g++`) |
| Qt | `linux_gcc_64`, version `6.8.3` |
| Configurations | Debug and Release |

System packages installed by the workflow:

```bash
sudo apt-get update
sudo apt-get install --yes --no-install-recommends g++ ninja-build
```

Only the compiler and the build tool are installed explicitly. Qt's own Linux
runtime dependencies are installed by the Qt setup step, which is why the
workflow does not add a long list of X11 or OpenGL packages by hand. The Linux
jobs do not install a desktop environment and do not start a display server.

The GCC preset uses Ninja and a single build type (`CMAKE_BUILD_TYPE`), so the
build and test presets do not need a configuration argument.

## 6. Compiler matrix

The required matrix is:

| Platform | Runner | Compiler | Configuration | Job name |
| --- | --- | --- | --- | --- |
| Windows | `windows-2022` | MSVC | Debug | Windows MSVC Debug |
| Windows | `windows-2022` | MSVC | Release | Windows MSVC Release |
| Linux | `ubuntu-24.04` | GCC | Debug | Linux GCC Debug |
| Linux | `ubuntu-24.04` | GCC | Release | Linux GCC Release |

The matrix uses `fail-fast: false`, so all four combinations report a result
even when one fails. A failure is easy to identify by the job name in the
**Actions** summary.

An additional **Linux Clang Debug** job compiles and tests with Clang. It is a
compatibility check, not a requirement: it is marked `continue-on-error: true`,
so a Clang-only problem is visible in the run summary without blocking a merge.
GCC remains the required Linux compiler. Clang uses the default libstdc++
standard library; libc++ is not assumed to be available.

## 7. CMake integration

CI uses the same presets developers use, so no configuration is duplicated in
the workflow:

```yaml
- name: Configure (${{ matrix.preset }})
  run: cmake --preset ${{ matrix.preset }} -DCMAKE_PREFIX_PATH="${{ env.QT_ROOT_DIR }}"

- name: Build (${{ matrix.preset }})
  run: cmake --build --preset ${{ matrix.preset }}

- name: Test (${{ matrix.preset }})
  run: ctest --preset ${{ matrix.preset }} --output-on-failure
```

- The configure preset sets the generator, architecture, and the Keymist build
  options (`KEYMIST_BUILD_APP=ON`, `KEYMIST_BUILD_TESTS=ON`,
  `KEYMIST_ENABLE_WARNINGS=ON`, `KEYMIST_ENABLE_INSTALL=ON`).
- The build preset selects the configuration on multi-configuration generators.
- The test preset points CTest at the configured build directory and enables
  `outputOnFailure`.
- `CMAKE_PREFIX_PATH` is set only so `find_package(Qt6)` finds the CI Qt kit. It
  is supplied from the Qt step's `QT_ROOT_DIR` environment variable, so no
  machine-specific path is hardcoded.

The only workflow-specific addition to the commands is
`-DCMAKE_PREFIX_PATH=...`. Everything else comes from the repository presets.
No CMake preset was changed for CI.

## 8. Qt dependency setup

Qt 6 is installed with the widely used
[`jurplel/install-qt-action`](https://github.com/jurplel/install-qt-action)
action, pinned to the stable `v4` major version:

```yaml
- name: Install Qt ${{ env.QT_VERSION }}
  uses: jurplel/install-qt-action@v4
  with:
    version: ${{ env.QT_VERSION }}
    arch: ${{ matrix.qt_arch }}
    cache: true
```

Why this mechanism:

- Qt is not preinstalled on the runners. The Windows application needs an
  MSVC-compatible Qt kit, and the action installs `win64_msvc2022_64`.
- On Ubuntu 24.04 the distribution's `qt6-base-dev` is older than the Qt 6.5
  minimum that the project enforces in `cmake/Dependencies.cmake`. The action
  installs a newer, official Qt kit instead of relaxing the project's minimum.
- The action downloads from the official Qt distribution and supports both
  platforms, so CI and local development can use the same Qt version.
- Only the base Qt modules are installed. Keymist links Qt Core, Gui, and
  Widgets, which are part of the base package; no extra Qt modules are added.

The version is pinned once in the workflow `env` block:

```yaml
env:
  QT_VERSION: "6.8.3"
```

The action exports `QT_ROOT_DIR` (the Qt installation prefix). The workflow uses
it for `CMAKE_PREFIX_PATH` rather than assuming a fixed install location.

If the project later moves to a Qt kit that is installed some other way (for
example a preinstalled tool cache), replace the Qt step and keep supplying
`CMAKE_PREFIX_PATH` to the configure step. Nothing else in the workflow depends
on how Qt was installed.

## 9. GoogleTest integration

GoogleTest is not installed by CI as a separate step. It is resolved by the
existing test-only dependency module, `cmake/TestDependencies.cmake`, exactly as
in a local build:

1. `find_package(GTest 1.14 QUIET)` for a locally installed copy.
2. Otherwise `FetchContent` fetches the pinned `v1.14.0` release tag.

Because the module is included only from `tests/CMakeLists.txt`, and the presets
enable tests, CI gets GoogleTest through the same path developers do. There is
no second GoogleTest version and no duplicated dependency management. The
fetched sources live under `build/<preset>/_deps/` and are never committed.

## 10. Test execution

Tests are executed with CTest using the test presets:

```yaml
- name: Test (${{ matrix.preset }})
  run: ctest --preset ${{ matrix.preset }} --output-on-failure
```

- `--output-on-failure` prints the output of failing tests in the log. The test
  presets also set `output.outputOnFailure`, so the flag is explicit here for
  readability.
- GoogleTest discovery registers each `TEST` and `TEST_F` as its own CTest
  entry. The suite contains the `cpp20_check` probe plus the logging,
  error-handling, and lifecycle suites.
- A job fails when CTest reports a failing test, so tests are never skipped
  silently. If tests were disabled by configuration, discovery would register
  nothing and the suite would be empty; the presets keep
  `KEYMIST_BUILD_TESTS=ON`, and the configure output shows the discovered test
  count, so an accidentally test-free build is visible in the log.

### Headless testing

The CI tests are **headless unit tests**. The `keymist_core_tests` and
`keymist_app_tests` executables link only the Qt-independent `keymist_core` and
`keymist_lifecycle` libraries. They do not create a window, do not initialize
`QApplication`, and do not require a display server.

As a result, the workflow does not install Xvfb and does not set
`QT_QPA_PLATFORM`. If Qt GUI integration tests are added later, they should run
in their own target and use the `offscreen` platform plugin
(`QT_QPA_PLATFORM=offscreen`) rather than a virtual display. This distinction is
described in [Unit testing](UNIT_TESTING.md#14-future-qt-testing-strategy).

## 11. Cache strategy

Caching targets the largest and most stable download: the Qt installation.

```yaml
uses: jurplel/install-qt-action@v4
with:
  cache: true
```

The action caches the Qt kit and derives the cache key from the Qt version and
architecture, so Windows and Linux caches never collide and a version change
invalidates the cache automatically. A cache miss simply downloads Qt again and
does not break the build. No separate `actions/cache` step is used for Qt.

Generated build output is **not** cached. It is large, changes on almost every
commit, and can hide stale-state bugs; rebuilding it is cheap compared with the
Qt download. The GoogleTest `FetchContent` clone is a shallow checkout of one
release tag and is fast enough that caching it would add complexity for little
gain, so it is left uncached.

## 12. Security permissions

The workflow requests the minimum permissions it needs:

```yaml
permissions:
  contents: read
```

- The jobs only check out and build code, so read-only repository access is
  sufficient. No `write` permission is requested.
- No secrets are used. Ordinary builds do not need a token or a personal access
  token, and the workflow does not read or print environment secrets.
- The workflow uses `pull_request`, never `pull_request_target`. Pull request
  code therefore runs with the restricted default token and without access to
  repository secrets, which is the safe choice for a build workflow.

## 13. How to investigate failed builds

1. Open the repository's **Actions** tab and select the failed run.
2. Read the job list. Each entry is named after its combination, for example
   **Windows MSVC Release** or **Linux GCC Debug**, so the failing platform and
   configuration are clear.
3. Open the failing job and expand the failing step:
   - **Configure** failures show the CMake output, including the Qt discovery
     error or a missing dependency.
   - **Build** failures show the compiler errors. The step is not configured to
     ignore errors, so a compile error fails the job.
   - **Test** failures show the CTest summary and, because of
     `--output-on-failure`, the output of each failing test.
4. The **Show toolchain versions** step prints the CMake version, and the
   configure step prints the detected compiler and Qt version. Compare them with
   the versions in this document.
5. To reproduce a failure locally, use the equivalent commands in section 14
   with the same preset named in the job.

The **Linux Clang Debug (informational)** job may fail without failing the
workflow. Its result is still shown in the run summary, so a Clang regression is
visible but does not block merges.

## 14. How to run equivalent commands locally

The CI commands are the project's presets, so the local equivalents differ only
in how Qt is provided.

### Windows (MSVC)

```powershell
# Point CMAKE_PREFIX_PATH at an MSVC Qt 6 kit, for example:
$env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"

cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
ctest --preset windows-msvc-debug --output-on-failure

cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release
ctest --preset windows-msvc-release --output-on-failure
```

### Linux (GCC)

```bash
# With an official Qt 6 kit, for example:
export CMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/gcc_64"

cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug --output-on-failure

cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release --output-on-failure
```

### Linux (Clang, informational)

```bash
export CMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/gcc_64"

cmake --preset linux-clang-debug
cmake --build --preset linux-clang-debug
ctest --preset linux-clang-debug --output-on-failure
```

To reproduce a run without Qt at all, configure with `KEYMIST_BUILD_APP=OFF`:

```bash
cmake --preset linux-gcc-debug -DKEYMIST_BUILD_APP=OFF
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug --output-on-failure
```

## 15. How to add future CI configurations

### Add a required platform or configuration

1. Add a configure, build, and test preset to `CMakePresets.json` following the
   existing naming pattern (`<platform>-<compiler>-<config>`).
2. Add one entry to the `build` job matrix in `.github/workflows/ci.yml`:

   ```yaml
   - name: Linux GCC RelWithDebInfo
     os: ubuntu-24.04
     preset: linux-gcc-relwithdebinfo
     qt_arch: linux_gcc_64
   ```

3. If the entry needs a different Qt architecture, set `qt_arch` accordingly.
4. Update the compiler matrix table in this document.

The shared steps need no changes: they are driven entirely by `matrix.preset`
and `matrix.qt_arch`.

### Add an optional compiler or platform

Add a separate job with `continue-on-error: true` and a clear `name` that marks
it informational, following the `linux-clang` job. Keep it out of the required
`build` matrix so it never blocks a merge.

### Change the Qt version

Edit the single `QT_VERSION` value in the workflow `env` block and update this
document. The Qt cache key includes the version, so the new version downloads
once and is cached afterward.

### Add a required system package on Linux

Add it to the `Install Linux build dependencies` step in the relevant job. Keep
the list minimal and prefer packages that the build genuinely requires. Do not
add a desktop environment or a display server for headless tests.
