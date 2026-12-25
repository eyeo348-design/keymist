# Windows Build, Run, and Packaging Guide for Keymist

This document explains how to build, run, test, and package the Keymist desktop
application on Windows using the provided `.bat` scripts. It is written for
someone who is not familiar with CMake.

## Required software

Before running any script, install the following:

| Tool | Version | Notes |
|------|---------|-------|
| Windows | 10 or 11 (x64) | Required |
| Visual Studio 2022 | Desktop development with C++ workload | Provides MSVC compiler and Windows SDK |
| CMake | 3.21 or newer | Must be on `PATH` |
| Qt 6 | 6.5 or newer, MSVC 2022 64-bit kit | Widgets module required |
| Git | Any recent version | Optional, used for commit metadata |

The Qt kit must match the compiler: use the **MSVC 2022 64-bit** kit, not a
MinGW kit. Record the kit path, for example:

```
C:/Qt/6.8.3/msvc2022_64
```

## Using the scripts

All scripts live in `scripts/windows/` and are run from the repository root:

```
D:\keymist v0.1> scripts\windows\build-keymist.bat
```

### 1. Build Keymist

`build-keymist.bat` configures and builds the application using the project's
existing CMake presets.

| Command | Effect |
|---------|--------|
| `scripts\windows\build-keymist.bat` | Build Debug configuration |
| `scripts\windows\build-keymist.bat Debug` | Build Debug configuration |
| `scripts\windows\build-keymist.bat Release` | Build Release configuration |

The script:

1. Checks that CMake and the MSVC compiler are available.
2. Prompts for the Qt kit path if `CMAKE_PREFIX_PATH` is not set.
3. Configures the project with `cmake --preset windows-msvc-debug` or
   `windows-msvc-release`.
4. Builds the `keymist` executable target.
5. Reports success and shows the executable location.

Build output goes to:

```
build\windows-msvc-debug\bin\Debug\keymist.exe
build\windows-msvc-release\bin\Release\keymist.exe
```

### 2. Run Keymist

`run-keymist.bat` launches the built executable.

| Command | Effect |
|---------|--------|
| `scripts\windows\run-keymist.bat` | Launch Debug build |
| `scripts\windows\run-keymist.bat Release` | Launch Release build |

If the executable is missing, the script asks whether to build it first. You can
also double-click `run-keymist.bat` in File Explorer.

### 3. Generate a Release executable

Use the Release configuration for a smaller, faster build suitable for testing:

```
scripts\windows\build-keymist.bat Release
```

The Release executable is at:

```
build\windows-msvc-release\bin\Release\keymist.exe
```

Keep Debug available for development and troubleshooting:

```
scripts\windows\build-keymist.bat Debug
```

### 4. Package the application

`package-keymist.bat` prepares a testable directory that can run on a machine
without Qt installed:

```
scripts\windows\package-keymist.bat Release
```

The package is created at:

```
dist\windows\Keymist\
```

It contains:

- `keymist.exe` — the actual application executable
- Qt runtime DLLs (Core, Gui, Widgets, platform plugins)
- Application resources (`about.txt`)
- License and third-party notices (`licenses/`)

The script uses `windeployqt` from your Qt kit to collect the correct Qt
runtime dependencies. It does **not** bundle development tools or arbitrary DLLs.

To launch the packaged application:

```
dist\windows\Keymist\keymist.exe
```

## Generated file locations

| Purpose | Path |
|---------|------|
| Build script | `scripts\windows\build-keymist.bat` |
| Run script | `scripts\windows\run-keymist.bat` |
| Package script | `scripts\windows\package-keymist.bat` |
| Debug executable | `build\windows-msvc-debug\bin\Debug\keymist.exe` |
| Release executable | `build\windows-msvc-release\bin\Release\keymist.exe` |
| Package directory | `dist\windows\Keymist\` |

The `build/` and `dist/` directories are generated and ignored by Git. Do not
commit them.

## Licensing and distribution

Keymist is licensed under **GPL-3.0-only**. The packaged directory preserves:

- `licenses/LICENSE` — Keymist's GPL-3.0-only license
- `licenses/THIRD_PARTY_NOTICES.md` — third-party component inventory
- `licenses/third_party/` — individual third-party license texts

Qt 6 is dynamically linked and is distributed under its own terms
(`LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only`).
See `THIRD_PARTY_NOTICES.md` for the full component inventory.

FFmpeg is **not** integrated in Keymist 0.1.0, so no FFmpeg runtime libraries
are included.

## Common build and runtime errors

| Symptom | Likely cause | Solution |
|---------|--------------|----------|
| `CMake is not installed or not on PATH` | CMake missing or not on PATH | Install CMake 3.21+ from https://cmake.org/download/ |
| `MSVC compiler (cl.exe) is not on PATH` | Not running from a developer prompt | Open a Developer Command Prompt for VS 2022 |
| `Qt 6.5 or newer is required ... but it was not found` | `CMAKE_PREFIX_PATH` not set or points to wrong kit | Set `CMAKE_PREFIX_PATH` to your Qt MSVC 2022 64-bit kit |
| `windeployqt.exe was not found` | `CMAKE_PREFIX_PATH` incomplete or missing Qt bin | Verify the path points to the Qt kit root (which contains `bin\`) |
| The packaged `.exe` exits immediately | Qt DLLs not found at runtime | Use the packaged directory produced by `package-keymist.bat`, which includes Qt DLLs via `windeployqt` |
| Build runs out of memory | Too many parallel jobs | Limit parallelism: `cmake --build --preset windows-msvc-release --parallel 2` |

### Troubleshooting missing DLLs and Qt plugins

If the packaged application fails to launch:

1. Confirm `windeployqt` ran without errors during packaging.
2. Confirm the Qt kit architecture matches the build (x64 MSVC).
3. Confirm you did not mix Debug and Release binaries (Debug DLLs with a
   Release executable, or vice versa).
4. Do not add random DLLs from your development machine's `PATH` to the package
   directory — `windeployqt` already copies the correct ones.

## Example session

```bat
:: Build the Release configuration
scripts\windows\build-keymist.bat Release

:: Run it
scripts\windows\run-keymist.bat Release

:: Package it for testing on another machine
scripts\windows\package-keymist.bat Release

:: Launch the package directly
dist\windows\Keymist\keymist.exe
```

## Related documentation

- `BUILDING.md` — full developer build guide for Windows and Linux
- `CMakePresets.json` — the CMake presets used by these scripts
- `docs/development/CMAKE_SETUP.md` — CMake options and setup
- `docs/development/QT6_SETUP.md` — Qt installation details
- `docs/development/MSVC_WINDOWS_SETUP.md` — Windows toolchain details
- `THIRD_PARTY_NOTICES.md` — third-party licenses and notices
- `LICENSE` — Keymist's GPL-3.0-only license
