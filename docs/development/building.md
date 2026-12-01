# Building Keymist from source

> This page is a companion to the root [BUILDING.md](../../BUILDING.md), which is
> the consolidated developer guide. For coding conventions, see
> [CODING_STANDARDS.md](../../CODING_STANDARDS.md).

Keymist 0.1.0 builds a minimal Qt 6 Widgets application and a C++20
verification program. Creating, configuring, and building the project does not
require FFmpeg; FFmpeg integration is planned for a later version. The
verification program can be built without Qt by configuring with
`-DKEYMIST_BUILD_APP=OFF`; see
[C++20 setup and verification](CPP20_SETUP.md). Qt installation, discovery, and
runtime deployment are covered in [Qt 6 Widgets setup](QT6_SETUP.md). Visual
Studio components, SDK checks, and MSVC diagnostics are covered in
[MSVC Windows setup](MSVC_WINDOWS_SETUP.md). Linux compilers, distribution
packages, and the optional Clang presets are covered in
[Linux toolchain setup](LINUX_TOOLCHAIN_SETUP.md). Optimization, debug symbols,
runtime libraries, sanitizers, and flag inspection are covered in
[Debug and Release configurations](BUILD_CONFIGURATIONS.md).

## Prerequisites

### Windows

- Windows 10 or 11 (x64)
- Visual Studio 2022 with the **Desktop development with C++** workload
  (MSVC compiler and a Windows 10/11 SDK)
- CMake 3.21 or newer
- Qt 6.5 or newer, MSVC 2022 64-bit kit, with the **Widgets** module
- Ninja (recommended) or the Visual Studio generator

Qt can be installed with the official Qt Online Installer or `aqtinstall`.
Record the kit path, for example `C:/Qt/6.8.3/msvc2022_64`. Component IDs,
`vswhere` checks, and SDK troubleshooting are in
[MSVC Windows setup](MSVC_WINDOWS_SETUP.md).

### Linux

- A C++20 compiler (GCC 11+ or Clang 14+)
- CMake 3.21 or newer
- Ninja or Make
- Qt 6.5+ development packages including Widgets

On Debian or Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev
```

Qt 6.5 or newer may need a newer distribution or a Qt-provided installation.
Record the kit path if it is not installed system-wide. GCC is the primary
compiler and Clang is optional; see
[Linux toolchain setup](LINUX_TOOLCHAIN_SETUP.md) for distribution-specific
packages, compiler detection, and the Clang presets.

## Configure and build

The recommended workflow is CMake presets. Each preset configures and builds in
its own directory under `build/`, so Debug and Release never overwrite each
other. Qt is not hardcoded; point `CMAKE_PREFIX_PATH` at your kit first.

### Windows presets

From a Visual Studio 2022 developer prompt:

```powershell
$env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
.\build\windows-msvc-debug\bin\Debug\keymist.exe
```

### Linux presets

```bash
export CMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64   # only if not system-wide
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
./build/linux-gcc-debug/bin/keymist
```

Release uses `windows-msvc-release` or `linux-gcc-release`. Clang uses
`linux-clang-debug` and `linux-clang-release` when `clang++` is installed.
Tests run with `ctest --preset <name>`. See
[CMake build system](CMAKE_SETUP.md) for the full preset list, options, and
troubleshooting.

### Manual configuration

Presets cover the supported configurations. Configure manually when you need a
different generator, compiler, or a build without Qt.

Always build outside the source tree. `build/` is ignored by Git.

#### Windows (MSVC + Ninja)

From a Visual Studio 2022 developer prompt. Ninja does not detect MSVC by
itself, so the environment must be initialized first; see
[MSVC Windows setup](MSVC_WINDOWS_SETUP.md#6-ninja-installation-and-verification).

```powershell
cmake -S . -B build -G Ninja `
    -DCMAKE_BUILD_TYPE=Debug `
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build
.\build\bin\keymist.exe
```

#### Windows (Visual Studio generator)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Debug
.\build\bin\Debug\keymist.exe
```

#### Linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
./build/bin/keymist
```

For a release build, configure with `-DCMAKE_BUILD_TYPE=Release` (single-config
generators) or build with `--config Release` (multi-config generators).

## Qt discovery

`find_package(Qt6 6.5 QUIET COMPONENTS Core Gui Widgets)` must locate a Qt 6
kit. If configuration fails with a message listing missing Qt components, point
CMake at the kit:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64
```

On Windows, use forward slashes in paths. Make sure the Qt kit matches the
compiler (for example, the MSVC 2022 64-bit kit with MSVC, not a MinGW kit).
See [Qt 6 Widgets setup](QT6_SETUP.md) for installation and diagnostics.

## Running the application

Preset builds place the executable at:

- `build/windows-msvc-debug/bin/Debug/keymist.exe` or
  `build/windows-msvc-release/bin/Release/keymist.exe`;
- `build/linux-gcc-debug/bin/keymist` or `build/linux-gcc-release/bin/keymist`.

Manual builds use `build/bin/` for single-config generators and
`build/bin/Debug/` or `build/bin/Release/` for multi-config generators.

On Windows, Qt DLLs are not copied next to the executable. Either add the Qt
`bin` directory to `PATH` or run `windeployqt` on the executable to create a
deployable folder:

```powershell
C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe .\build\bin\keymist.exe
```

Deployment and packaging are not part of version 0.1.0.

## Clean rebuild

```bash
cmake --build build --target clean
```

If configuration is stale or the toolchain changed, remove the build directory
and configure again. Do not commit the build directory.

## Troubleshooting

- **No CMAKE_CXX_COMPILER could be found (Windows):** rerun from a developer
  prompt, or install the MSVC workload and pass the full compiler path.
- **AUTOMOC errors:** confirm `Qt6::Widgets` was found and that the build
  directory was configured with the same Qt kit.
- **The window does not appear on Linux:** check that a display server is
  available. Headless sessions cannot show the placeholder window.
- **CMake reports a C++ standard error:** verify that the selected compiler
  supports C++20. MSVC 2019 16.11 or newer and GCC 11+ are recommended; the
  project does not fall back to older standards.
