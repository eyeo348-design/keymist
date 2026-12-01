# Dependency management

Keymist keeps its dependency handling deliberately small. This document records
the strategy, the dependencies currently in use, their versions, their license
status, and the rules for adding or updating a dependency.

It is the reference for the dependency configuration in `cmake/`. For the build
system it plugs into, see [CMake setup](CMAKE_SETUP.md); for the test framework,
see [Unit testing](UNIT_TESTING.md); for how CI obtains Qt and GoogleTest, see
[GitHub Actions CI](GITHUB_ACTIONS.md).

## 1. Strategy

Keymist uses three mechanisms, chosen per dependency by what the dependency is
and who maintains it:

| Mechanism | Used for | Example |
| --- | --- | --- |
| `find_package()` with imported targets | Dependencies maintained by the development environment or the platform | Qt 6, `Threads::Threads` |
| Pinned `FetchContent` | Small, source-only dependencies that must be reproducible without a system install | GoogleTest (tests only) |
| External install, never downloaded | Large frameworks that must be installed deliberately | Qt 6 |

Rules:

- Prefer `find_package()` and imported targets (`Qt6::Widgets`,
  `GTest::gtest_main`, `Threads::Threads`). Do not add global
  `include_directories()` or `link_directories()`.
- Use `FetchContent` only for small, source-only dependencies, and always pin an
  immutable release tag or commit. Never target a moving branch.
- Never download or rebuild a large framework such as Qt as part of the build.
- A normal application build (`KEYMIST_BUILD_TESTS=OFF`) downloads nothing.
- A required dependency that is missing must fail configuration with an
  actionable message.

Version pins live in one place: `cmake/Dependencies.cmake`.

```cmake
set(KEYMIST_QT_MIN_VERSION "6.5")
set(KEYMIST_GOOGLETEST_MIN_VERSION "1.14")
set(KEYMIST_GOOGLETEST_TAG "v1.14.0")
```

`cmake/TestDependencies.cmake` reads those variables, so a version is declared
once and used everywhere.

## 2. Why this strategy

- **Keymist is small.** It has one application target set and one test
  framework. A package manager such as vcpkg or Conan would add a second build
  system, a bootstrap step, and a large metadata cache for two dependencies.
- **Qt is large and externally maintained.** It is installed with the official
  Qt installer or a distribution package, not rebuilt. `find_package(Qt6 ...)`
  already integrates cleanly with the presets and with the Qt CMake API
  (`qt_add_executable`, `AUTOMOC`).
- **GoogleTest is the only source dependency.** It is a single small library,
  and `FetchContent` with a pinned tag gives reproducibility with no install
  step, no package registry, and no extra tooling.
- **The existing setup already worked.** The audit found that the project
  already followed this model; this task centralized the version pins, removed a
  duplicated `Threads` lookup, made the `FetchContent` fetch reuse-safe, and
  documented the policy and licenses. No mechanism was replaced.

### Why not vcpkg

vcpkg is not introduced. It would add meaningful cost for no current benefit:

- **Complexity:** a bootstrap step and a manifest, plus a second dependency
  resolution path to understand for a beginner contributor.
- **Windows and Linux:** vcpkg can build Qt, but that is a long, memory-hungry
  build (hours on the project's target hardware) for a framework the project
  already obtains as a prebuilt kit. Qt's own installer and the CI action are
  the supported path.
- **Build time and resources:** the project targets low- and mid-range machines;
  rebuilding Qt from source is the opposite of that goal.
- **Maintenance:** a vcpkg baseline that must be updated, plus triplets to keep
  aligned with MSVC and GCC.

If Keymist later needs several source-built C++ libraries (for example a
media-related stack), the decision can be revisited. It is not justified today.

## 3. Dependencies currently in use

| Dependency | Purpose | Required? | Needed at | Platforms | Configuration |
| --- | --- | --- | --- | --- | --- |
| Qt 6 (Core, Gui, Widgets) | GUI, event loop, application object | Yes, when `KEYMIST_BUILD_APP=ON` | Build and runtime | Windows, Linux | `cmake/Dependencies.cmake` |
| GoogleTest | Unit testing | Yes, when `KEYMIST_BUILD_TESTS=ON` | Build only (test targets) | Windows, Linux | `cmake/TestDependencies.cmake` |
| Threads | `std::thread` / `std::jthread` support | Yes (core always builds) | Build and runtime | Windows, Linux | `cmake/Dependencies.cmake` |
| Git | Read the commit hash for build metadata | No (optional) | Build only (configure) | Windows, Linux | `src/app/CMakeLists.txt` |

There are no vendored libraries in the repository and no FFmpeg integration yet.
FFmpeg is intentionally out of scope; its build and licensing model will be
decided when media code is actually written.

## 4. Dependency versions and sources

| Dependency | Version | Source | Obtained by |
| --- | --- | --- | --- |
| Qt 6 | `>= 6.5`; 6.8 LTS recommended; CI uses 6.8.3 | <https://www.qt.io/download> or the distribution | `find_package(Qt6 6.5 COMPONENTS Core Gui Widgets)` |
| GoogleTest | `>= 1.14`; fetched tag `v1.14.0` | <https://github.com/google/googletest> | `find_package(GTest 1.14)` else pinned `FetchContent` |
| Threads | platform | CMake `FindThreads` module | `find_package(Threads REQUIRED)` |
| Git | any | local install | `find_package(Git QUIET)` |

Windows and Linux use the same GoogleTest tag and the same Qt feature set. CI
pins Qt 6.8.3 for both platforms; local development may use any Qt 6.5 or newer,
and 6.8 LTS is recommended. The CI Qt version is declared once in
`.github/workflows/ci.yml` (`QT_VERSION`).

## 5. License information and verification status

The authoritative record of third-party components, copyright notices, license
texts, and redistribution obligations is
[`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md) at the repository root.
License texts are stored in `licenses/third_party/`. This section summarizes the
status; the notices document is the reference for compliance.

The full licensing analysis and the dependency acceptance rules are in
[LICENSE_AUDIT.md](LICENSE_AUDIT.md) and [LICENSING_POLICY.md](LICENSING_POLICY.md).
A dependency is not considered integrated until it satisfies the policy and has a
notices entry.

| Dependency | License | Verification | Redistribution obligations |
| --- | --- | --- | --- |
| Qt 6 (Core, Gui, Widgets) | LGPLv3, or GPLv2/GPLv3, or commercial (dual/triple licensed) | Verified from Qt's official licensing pages | See below; **requires legal review before distribution** |
| GoogleTest | BSD-3-Clause | Verified from the `LICENSE` file of the `v1.14.0` sources | Keep the copyright notice and disclaimer with binary redistributions |
| Threads | Part of the platform C/C++ runtime | N/A (not a separate third-party component) | None beyond the platform runtime |
| Git | Tool, not a distributed component | N/A | None; it is not linked or shipped |

### Qt 6

Qt is dual-licensed: commercial, or open source. The primary open-source license
is the GNU Lesser General Public License v3 (LGPLv3). Some Qt add-on modules are
GPL-only; Keymist uses only Qt Core, Gui, and Widgets, which are part of Qt Base
and are available under LGPLv3.

LGPLv3 obligations that matter for a closed-source commercial application
(informational, not legal advice):

- Ship the complete corresponding source of the LGPL libraries used, or a
  written offer to provide it.
- Link dynamically, or otherwise ensure the application remains "work that uses
  the library". Static linking of Qt would pull the application under LGPL
  unless its source is provided under LGPL.
- Allow the user to replace and re-link the LGPL libraries, including the
  ability to run the re-linked binary.
- Provide the LGPLv3 license text and a prominent notice that Qt is used.
- Note the LGPLv3 patent clauses.

Alternatively, a Qt commercial license removes these obligations. **This is an
open licensing decision that requires review by legal counsel before Keymist
distributes binaries.** It is not a build blocker and does not affect the
source tree.

### GoogleTest

BSD-3-Clause, verified from the fetched `v1.14.0` `LICENSE`. It is a test-only
dependency and is not linked into the application, so it is not part of a
distributed binary. If GoogleTest were ever redistributed in binary form, its
copyright notice and disclaimer would have to be reproduced.

### Verification status

- GoogleTest: **verified** against the license text shipped with `v1.14.0`.
- Qt: **verified** against Qt's official licensing pages; the licensing choice
  for Keymist is **unresolved and requires review**.
- No dependency has an unverified license at this time.

## 6. Installing external dependencies

Only Qt must be installed by hand. GoogleTest is fetched automatically for tests
unless it is already installed.

### Windows (MSVC)

1. Install Qt 6.8 LTS with the Qt Online Installer, selecting the **MSVC 2022
   64-bit** kit. Do not select a MinGW kit; the compiler and the Qt kit must
   match.
2. Point CMake at the kit, either in the environment or per command:

   ```powershell
   $env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
   cmake --preset windows-msvc-debug
   ```

3. Configure and build as usual. See
   [MSVC Windows setup](MSVC_WINDOWS_SETUP.md) for the full prerequisites.

### Linux (GCC)

1. Install the Qt 6 base development package, plus the compiler and Ninja:

   ```bash
   sudo apt update
   sudo apt install build-essential cmake ninja-build qt6-base-dev
   ```

2. If the distribution Qt is older than 6.5, install a newer Qt with the
   official Qt Online Installer and point `CMAKE_PREFIX_PATH` at its `gcc_64`
   directory:

   ```bash
   export CMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/gcc_64"
   cmake --preset linux-gcc-debug
   ```

3. See [Linux toolchain setup](LINUX_TOOLCHAIN_SETUP.md) for distribution
   package names and Clang notes.

## 7. Adding a new dependency

Do not add a dependency without a real implementation requirement. Before a new
dependency is accepted, record all of the following (in this document and in the
pull request):

1. **Name.**
2. **Exact version or immutable commit.**
3. **Official source** (project URL and the download or tag used).
4. **License identifier**, verified against the dependency's own license file.
5. **Purpose in Keymist** (which module needs it and why).
6. **Required or optional.**
7. **Build time, runtime, or both.**
8. **Supported platforms** (Windows, Linux, and whether Clang is covered).
9. **Build configuration** (which CMake option gates it).

Then wire it up:

- Add the version pin and discovery to `cmake/Dependencies.cmake`. For a test-only
  dependency, use `cmake/TestDependencies.cmake` instead and keep it out of
  production builds.
- Consume it through an imported target. Never add global include or link
  directories.
- Gate optional dependencies behind a clearly named option with a sensible
  default.
- Write an actionable `FATAL_ERROR` when a required dependency is missing.

Example for a `find_package()` dependency:

```cmake
# cmake/Dependencies.cmake
find_package(ZLIB 1.2 QUIET)

if(NOT ZLIB_FOUND)
    message(FATAL_ERROR
        "zlib 1.2 or newer is required. Install it with your package manager "
        "or point CMAKE_PREFIX_PATH at it.")
endif()

# src/<module>/CMakeLists.txt
target_link_libraries(keymist_media PRIVATE ZLIB::ZLIB)
```

Example for a small pinned source dependency (tests or a future module):

```cmake
include(FetchContent)

set(MYLIB_TAG "v1.2.3")  # immutable tag, never a branch

FetchContent_Declare(mylib
    GIT_REPOSITORY https://example.com/mylib.git
    GIT_TAG ${MYLIB_TAG}
    GIT_SHALLOW TRUE
    UPDATE_DISCONNECTED TRUE
)

FetchContent_MakeAvailable(mylib)
target_link_libraries(keymist_<module> PRIVATE mylib::mylib)
```

## 8. Pinning and updating versions

- The single source of truth for versions is `cmake/Dependencies.cmake`.
- GoogleTest is pinned to the immutable tag `v1.14.0`. The `find_package`
  minimum (`1.14`) only guards a locally installed copy.
- Qt is pinned to a minimum feature level (`6.5`); the CI workflow pins the
  exact tested version (`6.8.3`).

To update a version:

1. Change the value in `cmake/Dependencies.cmake`.
2. Update the tables in this document.
3. For Qt, update `QT_VERSION` in `.github/workflows/ci.yml` so CI tests the
   same version.
4. For GoogleTest, delete `build/<preset>/_deps` (or reconfigure from a clean
   build directory) so the new tag is downloaded; the fetch is update-disconnected
   by design.
5. Rebuild and run the tests.

Do not use floating versions such as a branch name or `latest`.

## 9. Offline builds

When the dependencies are already present, builds can run without network
access.

- **GoogleTest sources already downloaded:** the fetch is update-disconnected, so
  a reconfigure reuses `build/<preset>/_deps/googletest-src` without contacting
  the network. To forbid any network access even on a first configure, use a
  local GoogleTest or the fully-disconnected mode:

  ```bash
  cmake --preset linux-gcc-debug -DFETCHCONTENT_FULLY_DISCONNECTED=ON
  ```

  `FETCHCONTENT_FULLY_DISCONNECTED=ON` requires the content to already be
  populated; a clean build directory fails, which is expected.

- **Local GoogleTest instead of fetching:**

  ```powershell
  cmake --preset windows-msvc-debug -DKEYMIST_FETCH_GOOGLETEST=OFF
  ```

  Configure fails with an actionable message if no local GoogleTest is found.

- **Qt:** always installed locally. Set `CMAKE_PREFIX_PATH` to the kit. Nothing
  in the build downloads Qt.

## 10. Windows-specific instructions

- Compiler: MSVC from Visual Studio 2022 (the `windows-base` preset selects the
  Visual Studio generator and x64).
- Qt kit: the **MSVC 2022 64-bit** build. Mixing an MSVC compiler with a MinGW Qt
  kit fails at link time.
- GoogleTest: fetched automatically; `gtest_force_shared_crt` keeps its runtime
  matching Keymist's dynamic runtime (`/MD`, `/MDd`).
- Example:

  ```powershell
  $env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
  cmake --preset windows-msvc-debug
  cmake --build --preset windows-msvc-debug
  ctest --preset windows-msvc-debug --output-on-failure
  ```

## 11. Linux-specific instructions

- Compiler: GCC (the `linux-base` preset selects Ninja and `g++`). Clang is an
  optional compatibility target via the `linux-clang-*` presets.
- Qt: `qt6-base-dev` on Debian/Ubuntu, `qt6-qtbase-devel` on Fedora, `qt6-base`
  on Arch. If the distribution Qt is older than 6.5, use the official Qt
  installer.
- GoogleTest: fetched automatically with the same pinned tag as Windows.
- Example:

  ```bash
  export CMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/gcc_64"
  cmake --preset linux-gcc-debug
  cmake --build --preset linux-gcc-debug
  ctest --preset linux-gcc-debug --output-on-failure
  ```

## 12. Troubleshooting

| Symptom | Cause | Solution |
| --- | --- | --- |
| `Qt 6.5 or newer is required ... but it was not found` | Qt is missing or not on the search path | Set `CMAKE_PREFIX_PATH` to the Qt kit, or configure with `-DKEYMIST_BUILD_APP=OFF`. |
| `Missing components: Core, Gui, Widgets` | An incomplete Qt installation | Install the full Qt Base development package or a complete Qt kit. |
| `Could not find a package configuration file provided by "Qt6"` | CMake found no Qt config file | Check the kit path and that the kit matches the compiler (MSVC kit for MSVC, GCC kit for GCC). |
| `GoogleTest 1.14 or newer was not found, and automatic fetching is disabled` | `KEYMIST_FETCH_GOOGLETEST=OFF` with no local GoogleTest | Install GoogleTest and set `CMAKE_PREFIX_PATH`, or configure with `-DKEYMIST_FETCH_GOOGLETEST=ON`. |
| Configure hangs or fails while fetching GoogleTest | No network access | Install GoogleTest locally and use `-DKEYMIST_FETCH_GOOGLETEST=OFF`, or pre-populate the sources and use `-DFETCHCONTENT_FULLY_DISCONNECTED=ON`. |
| A new GoogleTest tag is not picked up | The fetch is update-disconnected | Delete `build/<preset>/_deps` and reconfigure. |
| `CMake Error: ... compiler ... ABI` or link errors against Qt | MSVC mixed with a MinGW Qt kit, or a compiler mismatch | Install the Qt kit that matches the compiler. |
| `Threads::Threads` target not found | A module was built outside the normal root configuration | Configure through the root `CMakeLists.txt`, which includes `cmake/Dependencies.cmake`. |
| Tests are not configured | `KEYMIST_BUILD_TESTS=OFF` | Reconfigure with `-DKEYMIST_BUILD_TESTS=ON`. |
| Qt is found on Linux but is too old | The distribution Qt predates 6.5 | Install a newer Qt with the official installer and set `CMAKE_PREFIX_PATH`. |
