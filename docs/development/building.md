# Building Keymist from source

Keymist 0.1.0 builds a minimal Qt 6 Widgets executable and a C++20
verification program. Creating, configuring, and building the project does not
require FFmpeg; FFmpeg integration is planned for a later version. The
verification program can be built without Qt by configuring with
`-DKEYMIST_BUILD_APP=OFF`; see
[C++20 setup and verification](CPP20_SETUP.md).

## Prerequisites

### Windows

- Windows 10 or 11 (x64)
- Visual Studio 2022 with the **Desktop development with C++** workload
  (MSVC compiler and a Windows 10/11 SDK)
- CMake 3.21 or newer
- Qt 6.5 or newer, MSVC 2022 64-bit kit, with the **Widgets** module
- Ninja (recommended) or the Visual Studio generator

Qt can be installed with the official Qt Online Installer or `aqtinstall`.
Record the kit path, for example `C:/Qt/6.8.3/msvc2022_64`.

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
Record the kit path if it is not installed system-wide.

## Configure and build

Always build outside the source tree. `build/` is ignored by Git.

### Windows (MSVC + Ninja)

From a Visual Studio 2022 developer prompt:

```powershell
cmake -S . -B build -G Ninja `
    -DCMAKE_BUILD_TYPE=Debug `
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build
.\build\bin\keymist.exe
```

### Windows (Visual Studio generator)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Debug
.\build\bin\Debug\keymist.exe
```

### Linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
./build/bin/keymist
```

For a release build, configure with `-DCMAKE_BUILD_TYPE=Release` (single-config
generators) or build with `--config Release` (multi-config generators).

## Qt discovery

`find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)` must locate a Qt 6 kit. If
configuration fails with `Could not find a package configuration file provided
by "Qt6"`, point CMake at the kit:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64
```

On Windows, use forward slashes in paths. Make sure the Qt kit matches the
compiler (for example, the MSVC 2022 64-bit kit with MSVC, not a MinGW kit).

## Running the application

The executable is written to:

- `build/bin/` for single-config generators;
- `build/bin/Debug/` or `build/bin/Release/` for multi-config generators.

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
