# Qt 6 Widgets setup

Keymist uses Qt 6 Widgets for its desktop user interface. This document covers
the supported Qt version, the required components, installation on Windows and
Linux, how CMake discovers Qt, and how to configure, build, run, and diagnose
the application.

The interface implemented in 0.1.0 is a minimal verification window. The editor
panels are added in later phases; this document describes the Qt foundation they
build on.

## 1. Supported Qt 6 requirements

| Requirement | Value |
| --- | --- |
| Minimum Qt version | 6.5 |
| Recommended | Qt 6.8 LTS |
| Verified with | Qt 6.8.3, MSVC 2022 64-bit |
| UI technology | Qt Widgets (not Qt Quick/QML) |
| C++ standard | C++20 |
| CMake minimum | 3.21 |

The project requests Qt 6.5 because that is the oldest release that provides the
CMake API and Widgets behavior Keymist relies on. Newer 6.x releases are
supported. Qt 5 is not supported.

The Qt kit must match the compiler: use the **MSVC 2022 64-bit** kit with MSVC
and the **GCC 64-bit** kit with GCC. A MinGW kit will not link against an MSVC
build.

## 2. Required Qt components

Keymist links only these modules:

| Module | Imported target | Purpose |
| --- | --- | --- |
| Qt Core | `Qt6::Core` | Application object, event loop, strings, files, resources |
| Qt Gui | `Qt6::Gui` | Window system integration, high-DPI handling, fonts |
| Qt Widgets | `Qt6::Widgets` | `QMainWindow`, widgets, layouts |

No other Qt modules are used. Qt Multimedia, Qt Network, Qt OpenGL, Qt Quick,
and QML are deliberately absent until a feature requires them.

## 3. Windows installation

1. Install **Visual Studio 2022** with the **Desktop development with C++**
   workload. This provides MSVC, a Windows SDK, and CMake.
2. Install Qt 6.5 or newer with the **Qt Online Installer** (see section 5).
   Select the **MSVC 2022 64-bit** component. Qt Widgets is included in the
   base Qt 6 installation; no additional module is required.
3. Note the kit path, for example `C:/Qt/6.8.3/msvc2022_64`.
4. Point CMake at the kit from a Developer PowerShell:

   ```powershell
   $env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
   ```

The path is machine-specific and is never written into the repository. Set it
per shell or persist it in your user environment; do not edit CMake files to
insert it.

Qt Creator is optional. The command-line workflow below uses CMake and the
Visual Studio generator directly.

## 4. Linux installation

Install Qt 6.5 or newer with the distribution packages when the distribution
provides a new enough release.

Debian or Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev
```

Fedora:

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel
```

Arch Linux:

```bash
sudo pacman -S base-devel cmake ninja qt6-base
```

The development package provides CMake config files, headers, the `uic`, `moc`,
and `rcc` tools, and the Widgets libraries. At runtime, the `xcb` platform
plugin needs the usual X11/XCB libraries; most desktop installations already
have them. On minimal systems install the platform dependencies, for example
`libxcb-cursor0` on Debian/Ubuntu.

If the distribution ships Qt older than 6.5, use the official Qt Online
Installer or the distribution's backports rather than downgrading the project
requirement. When Qt is installed outside the system prefix, export it:

```bash
export CMAKE_PREFIX_PATH=/opt/Qt/6.8.3/gcc_64
```

Compiler requirements, distribution package lists, and the optional Clang
presets are covered in [Linux toolchain setup](LINUX_TOOLCHAIN_SETUP.md).

## 5. Installing Qt with the official installer

The Qt Online Installer is the supported way to get a specific Qt version and
compiler kit on either platform. Qt requires an account; review the Qt licensing
options before choosing a kit.

1. Download the installer from <https://www.qt.io/download-qt-installer>.
2. Sign in and choose **Custom installation**.
3. Select a Qt 6 release (6.8 LTS recommended) and the kit that matches your
   compiler:
   - Windows: **MSVC 2022 64-bit**;
   - Linux: **Desktop GCC 64-bit**.
4. Qt Widgets is part of the base Qt 6 installation; no additional module is
   required.
5. Finish the installation and note the kit directory.

Keymist never downloads or installs Qt automatically. Installation is always an
explicit developer action.

## 6. How CMake discovers Qt

Discovery lives in `cmake/Dependencies.cmake` and runs only when
`KEYMIST_BUILD_APP` is `ON`:

```cmake
find_package(Qt6 6.5 QUIET COMPONENTS Core Gui Widgets)
```

If Qt is missing, configuration stops with an error that lists the missing
components and explains how to point CMake at a kit or disable the application.
The application target then links imported targets:

```cmake
target_link_libraries(keymist PRIVATE
    keymist_compile_options
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)
```

Imported targets carry include directories, compile definitions, and link
libraries, so the project uses no global `include_directories()` or
`link_directories()` and no hardcoded Qt paths.

CMake finds Qt through, in order of preference:

1. `-DCMAKE_PREFIX_PATH=<qt-kit>` passed to the configure command;
2. the `CMAKE_PREFIX_PATH` environment variable;
3. the `Qt6_DIR` cache variable pointing at `lib/cmake/Qt6`;
4. standard system locations, including distribution packages on Linux.

A successful configure prints:

```text
-- Found Qt 6.8.3 (Core, Gui, Widgets)
```

## 7. How to configure the project

Presets are defined in `CMakePresets.json`. Set the Qt prefix first, then
configure:

Windows (Developer PowerShell for VS 2022):

```powershell
$env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
cmake --preset windows-msvc-debug
```

Linux:

```bash
export CMAKE_PREFIX_PATH=/opt/Qt/6.8.3/gcc_64   # omit if Qt is system-wide
cmake --preset linux-gcc-debug
```

To configure without Qt (tests and the C++20 check only):

```powershell
cmake -S . -B build/toolchain -G Ninja -DKEYMIST_BUILD_APP=OFF
```

```bash
cmake -S . -B build/toolchain -G Ninja -DKEYMIST_BUILD_APP=OFF
```

## 8. How to build the application

```powershell
cmake --build --preset windows-msvc-debug
```

```bash
cmake --build --preset linux-gcc-debug
```

Release uses the matching `-release` presets. The executable is written to:

- `build/windows-msvc-debug/bin/Debug/keymist.exe` (multi-config generator);
- `build/linux-gcc-debug/bin/keymist` (single-config generator).

Qt code generation is enabled in `src/app/CMakeLists.txt` and
`src/ui/CMakeLists.txt`:

- `CMAKE_AUTOMOC` compiles `Q_OBJECT` classes such as `MainWindow` in the UI
  library;
- `CMAKE_AUTOUIC` generates `ui_*.h` from `.ui` files referenced by an include;
- `CMAKE_AUTORCC` compiles `resources/resources.qrc` into the executable.

It is scoped to the Qt consumer directories so tests and future non-Qt modules
do not require Qt.

## 9. How to run the application

On Windows, the Qt DLLs must be reachable. Either add the kit's `bin` directory
to `PATH`:

```powershell
$env:PATH = "C:/Qt/6.8.3/msvc2022_64/bin;$env:PATH"
.\build\windows-msvc-debug\bin\Debug\keymist.exe
```

or deploy the runtime next to the executable:

```powershell
C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe `
    .\build\windows-msvc-release\bin\Release\keymist.exe
```

On Linux, run the binary directly:

```bash
./build/linux-gcc-debug/bin/keymist
```

A graphical session is required. In a headless environment, use the offscreen
platform plugin to verify startup without a display:

```powershell
.\build\windows-msvc-debug\bin\Debug\keymist.exe -platform offscreen
```

```bash
./build/linux-gcc-debug/bin/keymist -platform offscreen
```

Deployment and packaging are not part of version 0.1.0.

## 10. Common Qt configuration errors

| Message or symptom | Cause | Solution |
| --- | --- | --- |
| `Qt 6.5 or newer is required ... but it was not found` | Qt is absent or not on the search path | Set `CMAKE_PREFIX_PATH` to the kit, or configure with `-DKEYMIST_BUILD_APP=OFF`. |
| `Missing components: Widgets` | The kit lacks the Widgets module | Reinstall Qt with Qt Widgets selected, or add the distribution's Widgets development package. |
| `Could not find a package configuration file provided by "Qt6"` | CMake found no `Qt6Config.cmake` | Check the prefix points at the kit root (the directory containing `lib/cmake/Qt6`), not at `bin` or `include`. |
| Configure succeeds, link fails with unresolved Qt symbols | The Qt kit does not match the compiler | Use the MSVC 2022 64-bit kit with MSVC, the GCC 64-bit kit with GCC. |
| `Qt6 requires a C++17 compiler` or similar | An old compiler or an old Qt kit | Use a C++20 compiler and Qt 6.5+. |
| `error C1083: Cannot open include file: 'ui_*.h'` | AUTOUIC did not find the `.ui` file | Keep the `.ui` next to the source that includes `ui_<name>.h`, or add `AUTOUIC_SEARCH_PATHS`. |
| `moc` errors about missing `Q_OBJECT` | A `QObject` subclass is missing `Q_OBJECT`, or AUTOMOC is off | Add `Q_OBJECT` and confirm `CMAKE_AUTOMOC` is `ON` for the target. |
| Application starts, then reports `could not find or load the Qt platform plugin "windows"` | The platform plugin directory is not found | Run `windeployqt` or add the Qt `bin` directory to `PATH`. |
| `qt.qpa.xcb: could not connect to display` (Linux) | No graphical session | Run inside a desktop session, or use `-platform offscreen` for a startup check. |
| `qt.qpa.plugin: Could not load the Qt platform plugin "xcb"` (Linux) | Missing XCB runtime libraries | Install the distribution's XCB/platform packages, for example `libxcb-cursor0`. |
| CMake ignores a backslash Qt path on Windows | Backslashes are escape characters in CMake | Use forward slashes, for example `C:/Qt/6.8.3/msvc2022_64`. |
| Changes to a `.ui` file do not appear | The build reused stale autogen output | Rebuild; if needed, delete the build directory and reconfigure. |

For compiler and preset problems that are not Qt-specific, see
[CMake build system](CMAKE_SETUP.md).

## 11. How to verify the installed Qt version

Ask Qt directly:

```powershell
C:\Qt\6.8.3\msvc2022_64\bin\qmake.exe -query QT_VERSION
```

```bash
qmake6 -query QT_VERSION      # Debian/Ubuntu package name
qmake -query QT_VERSION       # Qt installer or other distributions
```

Other checks:

```powershell
# CMake config package location and version
Get-Content "C:/Qt/6.8.3/msvc2022_64/lib/cmake/Qt6/Qt6ConfigVersion.cmake" |
    Select-String PACKAGE_VERSION
```

```bash
# Development tools from the selected kit
moc --version
uic --version
```

The most reliable project-level check is the configure output:

```text
-- Found Qt 6.8.3 (Core, Gui, Widgets)
```

`Qt6Core_VERSION`, `Qt6Gui_VERSION`, and `Qt6Widgets_VERSION` are also set by
CMake after a successful `find_package`.

## Application structure

```text
src/app/
├── main.cpp                     Process entry point
└── application/
    ├── Application.h            QApplication subclass, startup policy
    └── Application.cpp
src/ui/
├── include/keymist/ui/
│   └── MainWindow.h             Minimal QMainWindow, Q_OBJECT
└── src/
    └── MainWindow.cpp
resources/
├── resources.qrc                Qt resource file (prefix /app)
└── about.txt                    Startup message loaded from :/app/about.txt
```

- `main()` constructs `keymist::Application` and calls `run()`.
- `Application` sets the application name and version, then creates the window
  on the stack and enters the event loop. The window is destroyed before the
  `QApplication` object, so shutdown order is correct.
- `MainWindow` lives in the `keymist_ui` static library, which the executable
  links. It owns its central widget through Qt parent-child ownership, so no
  manual `delete` calls are needed.
- `resources.qrc` is compiled by AUTORCC into the executable. Add future assets
  under their own prefix and load them through `:/<prefix>/<file>`.

The full directory layout and conventions are in
[Project structure](../architecture/PROJECT_STRUCTURE.md).

## High-DPI behavior

Qt 6 enables high-DPI scaling by default, so Keymist does not call the removed
`Qt::AA_EnableHighDpiScaling` or `Qt::AA_UseHighDpiPixmaps` attributes. The main
window uses an initial size in device-independent pixels and no fixed size or
fixed-size policy, so it scales with the display and can be resized freely.

To exercise a different scale factor without changing system settings:

```powershell
$env:QT_SCALE_FACTOR = "1.5"
.\build\windows-msvc-debug\bin\Debug\keymist.exe
```

```bash
QT_SCALE_FACTOR=1.5 ./build/linux-gcc-debug/bin/keymist
```

Do not hardcode a scale factor or a display-specific size in the application.
