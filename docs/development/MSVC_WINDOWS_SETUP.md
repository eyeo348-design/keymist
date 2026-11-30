# MSVC Windows setup

This document describes the Microsoft C++ toolchain Keymist targets on Windows:
Visual Studio 2022 (or newer), MSVC v143 or newer, a Windows 10/11 SDK, CMake,
optional Ninja, Qt 6 Widgets, and Git. It covers detection, configuration,
building, testing, diagnostics, and the runtime strategy. Debug/Release flags,
sanitizers, and flag inspection are covered in
[Debug and Release configurations](BUILD_CONFIGURATIONS.md).

The commands are PowerShell unless a step explicitly uses `cmd.exe`. Paths in
examples are placeholders; Keymist never stores machine-specific paths in the
repository.

## Verified environment

The following was detected and exercised on the development machine used for
Keymist 0.1.0. Treat it as a reference, not as a requirement to match exactly.

| Component | Verified value |
| --- | --- |
| Windows | Windows 10 Pro 10.0.19045, x64 |
| Visual Studio | Build Tools 2022 17.14.37906.3 |
| MSVC compiler | 19.44.35230.0 (toolset 14.44.35207) |
| Windows SDK | 10.0.19041.0 |
| CMake | 4.4.4 |
| Ninja | 1.13.2 |
| Git | 2.55.0.windows.5 |
| Qt | 6.8.3, `msvc2022_64`, `QMAKE_XSPEC=win32-msvc` |
| Generator | Visual Studio 17 2022 x64 and Ninja + MSVC |
| Architecture | x64 (`8664 machine (x64)`) |
| Runtime | `/MDd` Debug, `/MD` Release |

Items marked "verified" below were actually executed in this environment.
Anything described as "documented" or "prepared" was not run here.

## 1. Supported Visual Studio versions

| Requirement | Supported |
| --- | --- |
| Visual Studio | 2022 (17.x) or newer |
| Installation type | Full Visual Studio or Build Tools |
| MSVC toolset | v143 (14.3x) or newer |
| Minimum compiler | MSVC 19.30 |
| Verified | Build Tools 2022 17.14 with MSVC 19.44 |

The project enforces a minimum of MSVC 19.30 in `cmake/CompilerSettings.cmake`
and stops with a clear error on older compilers. Newer toolsets are accepted.

Visual Studio **Build Tools** is sufficient: the IDE is not required to
configure, build, or test Keymist. A full Visual Studio installation is only
needed if you want the integrated debugger and editor.

## 2. Required Visual Studio workloads

The mandatory workload is:

- **Desktop development with C++** (`Microsoft.VisualStudio.Workload.NativeDesktop`).

Inside that workload, the mandatory components are:

| Component ID | Purpose |
| --- | --- |
| `Microsoft.VisualStudio.Component.VC.Tools.x86.x64` | MSVC compiler, linker, `dumpbin` |
| `Microsoft.VisualStudio.Component.VC.CMake.Project` | CMake integration for Visual Studio |
| `Microsoft.VisualStudio.Component.Windows10SDK.*` or `Windows11SDK.*` | Windows SDK headers and libraries |

Optional components:

| Component | Why it is optional |
| --- | --- |
| Ninja | Faster builds; the Visual Studio generator also works |
| Clang tools for Windows | Only if you choose a Clang toolchain |
| Additional debugging tools | Convenience; the standard debugger is enough |

A Build Tools installation may report the workload metapackage as absent while
still providing all required compiler components. Check the component IDs, not
only the workload name:

```powershell
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"

$components = @(
    "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
    "Microsoft.VisualStudio.Component.VC.CMake.Project",
    "Microsoft.VisualStudio.Component.Windows10SDK.19041"
)

foreach ($component in $components) {
    $found = & $vswhere -all -products * -requires $component -property installationPath 2>$null
    if ($found) { "PRESENT : $component" } else { "MISSING : $component" }
}
```

Do not install workloads that the project does not use.

## 3. Required MSVC components

A working MSVC toolchain provides:

- `cl.exe` — compiler.
- `link.exe` — linker.
- `dumpbin.exe` — binary inspection (architecture, imports, symbols).
- `lib.exe` — static library tool.
- The C++ standard library and the Universal CRT.
- The MSVC redistributable runtime (`vcruntime140*.dll`, `msvcp140*.dll`).

All of these are part of `VC.Tools.x86.x64`. The MSVC toolset is versioned
under `VC\Tools\MSVC\<toolset>`; do not hardcode that path. Locate it through
`vswhere` and `vcvars64.bat`:

```powershell
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath

$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
cmd /c "`"$vcvars`" >nul && where cl && where link && where dumpbin"
```

## 4. Required Windows SDK

Keymist needs one Windows 10 or Windows 11 SDK that contains the x64 headers,
libraries, and `rc.exe`. The verified machine uses **10.0.19041.0**; 10.0.22621
and newer also work.

Detect the installed SDK versions:

```powershell
Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\Include" -Directory |
    Select-Object -ExpandProperty Name
```

Detect the SDK libraries as well:

```powershell
Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\Lib" -Directory |
    Select-Object -ExpandProperty Name
```

CMake selects a default SDK for the Visual Studio generator. To pin one:

```powershell
cmake --preset windows-msvc-debug -DCMAKE_SYSTEM_VERSION=10.0.19041.0
```

Do not pin an SDK in `CMakePresets.json` unless the project genuinely requires
it; a range of SDKs should remain usable.

## 5. CMake installation and verification

Keymist requires **CMake 3.21 or newer**. The verified environment uses 4.4.4.
Use either the standalone CMake installer or the copy bundled with Visual
Studio; both are acceptable.

```powershell
cmake --version
cmake --help | Select-String "Visual Studio 17 2022"
```

The second command confirms that the installed CMake supports the Visual Studio
2022 generator. If it prints nothing, update CMake or use a newer generator.

Check that the project presets are visible:

```powershell
cmake --list-presets
```

Expected:

```text
"windows-msvc-debug"   - Windows MSVC Debug
"windows-msvc-release" - Windows MSVC Release
"linux-gcc-debug"      - Linux GCC Debug
"linux-gcc-release"    - Linux GCC Release
```

## 6. Ninja installation and verification

Ninja is optional. Install it with Visual Studio's optional Ninja component,
the Visual Studio bundled copy, or a package manager such as
`winget install Ninja-build.Ninja`.

```powershell
ninja --version
```

Ninja does **not** discover MSVC by itself. It must run inside an environment
where `cl.exe` is already on `PATH`, normally the one created by
`vcvars64.bat`:

```powershell
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"

cmd /c "`"$vcvars`" >nul && ninja --version && cl 2>&1"
```

A Ninja build without that environment fails with an error such as
`CMAKE_CXX_COMPILER not set` or `cl.exe is not recognized`. The project does not
add Ninja presets; use the Visual Studio presets for normal work and the manual
commands in [CMake build system](CMAKE_SETUP.md) for Ninja.

## 7. Qt 6 MSVC kit requirements

Keymist requires **Qt 6.5 or newer** with the Core, Gui, and Widgets modules.
The kit must match the compiler and architecture:

| Requirement | Value |
| --- | --- |
| Qt version | 6.5 or newer (6.8 LTS recommended) |
| Windows kit | `msvc2022_64` |
| `QMAKE_XSPEC` | `win32-msvc` |
| Architecture | x64 |
| Libraries | Both `Qt6*.lib` and `Qt6*d.lib` |
| Runtime | Both `Qt6*.dll` and `Qt6*d.dll` |
| CMake package | `<kit>/lib/cmake/Qt6/Qt6Config.cmake` |

Never mix a MinGW-built Qt with an MSVC application, and never mix an x86 kit
with an x64 build. A debug build needs the `d` libraries and DLLs; a release
build needs the non-`d` ones. The Qt Online Installer provides both.

Verify the kit:

```powershell
$qt = "C:/Qt/6.8.3/msvc2022_64"   # example only

& "$qt/bin/qmake.exe" -query QT_VERSION
& "$qt/bin/qmake.exe" -query QMAKE_XSPEC
& "$qt/bin/qmake.exe" -query QT_INSTALL_PREFIX

Get-ChildItem "$qt/lib" -Filter "Qt6Core*.lib" | Select-Object -ExpandProperty Name
Get-ChildItem "$qt/lib" -Filter "Qt6Widgets*.lib" | Select-Object -ExpandProperty Name
Get-ChildItem "$qt/plugins/platforms" -Filter "qwindows*.dll" |
    Select-Object -ExpandProperty Name
```

Qt's CMake package validates its host tools at configure time. A partially
removed kit fails with an error such as:

```text
The imported target "Qt6::syncqt" references the file
   ".../bin/syncqt.exe"
but this file does not exist.
```

Reinstall the same Qt kit (or the `qtbase` archive) rather than editing Qt's
CMake files. Do not download a different Qt kit automatically; see
[Qt 6 Widgets setup](QT6_SETUP.md) for installation options.

## 8. How to verify cl.exe

In a **Developer PowerShell for VS 2022**, `cl` is already available:

```powershell
cl 2>&1 | Select-Object -First 3
```

Expected output begins with:

```text
Microsoft (R) C/C++ Optimizing Compiler Version 19.44.35230 for x64
```

From a normal PowerShell, initialize the environment first:

```powershell
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"

cmd /c "`"$vcvars`" >nul && cl 2>&1" | Select-Object -First 3
```

To prove C++20 support, compile a small probe with the project's flags:

```powershell
$probe = Join-Path $env:TEMP "keymist-cpp20-probe.cpp"
@'
#include <concepts>
#include <cstdio>
#include <format>
#include <span>
#include <string>

static_assert(__cplusplus >= 202002L, "C++20 required");

template <std::integral T>
constexpr T twice(T value) { return value + value; }
static_assert(twice(21) == 42);

int main()
{
    int values[3]{1, 2, 3};
    std::span<int> view{values};
    const std::string text = std::format("{}-{}", "Keymist", view.size());
    std::printf("__cplusplus=%ld _MSVC_LANG=%ld %s\n",
                static_cast<long>(__cplusplus),
                static_cast<long>(_MSVC_LANG),
                text.c_str());
    return text == "Keymist-3" ? 0 : 1;
}
'@ | Set-Content -Path $probe -Encoding ascii

cmd /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /permissive- /W4 /Zc:__cplusplus /EHsc `"$probe`" /Fe`"$env:TEMP\keymist-cpp20-probe.exe`""
& "$env:TEMP\keymist-cpp20-probe.exe"
```

Expected:

```text
__cplusplus=202002 _MSVC_LANG=202002 Keymist-3
```

`/Zc:__cplusplus` is required; without it MSVC reports `199711L` even in C++20
mode.

## 9. How to configure the project

Presets are defined in `CMakePresets.json`:

| Preset | Generator | Architecture | Configuration |
| --- | --- | --- | --- |
| `windows-msvc-debug` | Visual Studio 17 2022 | x64 | Debug |
| `windows-msvc-release` | Visual Studio 17 2022 | x64 | Release |

Set the Qt prefix, then configure:

```powershell
$env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"

cmake --preset windows-msvc-debug
cmake --preset windows-msvc-release
```

Use forward slashes in CMake paths. Backslashes are escape characters.

A successful configure reports:

```text
-- The CXX compiler identification is MSVC 19.44.35230.0
-- Keymist compiler: MSVC 19.44.35230.0 (C++20)
-- Found Qt 6.8.3 (Core, Gui, Widgets)
```

Each preset uses its own binary directory (`build/windows-msvc-debug` and
`build/windows-msvc-release`), so the configurations never overwrite each
other. Qt is discovered only when `KEYMIST_BUILD_APP=ON`; configure with
`-DKEYMIST_BUILD_APP=OFF` to build without Qt.

## 10. How to build Debug

```powershell
cmake --build --preset windows-msvc-debug
```

Output:

```text
build/windows-msvc-debug/bin/Debug/keymist.exe
build/windows-msvc-debug/bin/Debug/keymist.pdb
```

The Debug configuration uses:

- `/std:c++20`, `/permissive-`, `/W4`, `/Zc:__cplusplus`;
- `/MDd` (debug dynamic CRT);
- `/Zi` plus a program database (`.pdb`);
- no `/WX`; warnings are reported but never fatal.

The application links the debug Qt DLLs (`Qt6Cored.dll`, `Qt6Guid.dll`,
`Qt6Widgetsd.dll`) and the debug CRT (`MSVCP140D.dll`,
`VCRUNTIME140D.dll`, `ucrtbased.dll`).

## 11. How to build Release

```powershell
cmake --build --preset windows-msvc-release
```

Output:

```text
build/windows-msvc-release/bin/Release/keymist.exe
```

The Release configuration uses:

- `/std:c++20`, `/permissive-`, `/W4`, `/Zc:__cplusplus`;
- `/MD` (release dynamic CRT);
- `/O2` and `NDEBUG`;
- no `.pdb` by default, because CMake's `Release` flags omit `/Zi`.

If you need Release symbols for crash analysis, build the `RelWithDebInfo`
configuration instead:

```powershell
cmake --build build/windows-msvc-release --config RelWithDebInfo
```

The application links the release Qt DLLs (`Qt6Core.dll`, `Qt6Gui.dll`,
`Qt6Widgets.dll`) and the release CRT (`VCRUNTIME140.dll` plus the UCRT;
`MSVCP140.dll` appears when the C++ standard library is used).

## 12. How to run tests

```powershell
ctest --preset windows-msvc-debug --output-on-failure
ctest --preset windows-msvc-release --output-on-failure
```

The current suite contains the `cpp20_check` executable, which verifies the
compiler mode and core C++20 features. A passing run ends with:

```text
100% tests passed out of 1
```

Run the application itself with the Qt `bin` directory on `PATH`:

```powershell
$env:PATH = "C:/Qt/6.8.3/msvc2022_64/bin;$env:PATH"
.\build\windows-msvc-debug\bin\Debug\keymist.exe
```

On a headless machine, verify startup without a display:

```powershell
.\build\windows-msvc-release\bin\Release\keymist.exe -platform offscreen
```

## 13. Common MSVC errors

| Symptom | Cause | Corrective action |
| --- | --- | --- |
| `'cl' is not recognized` | The MSVC environment is not initialized | Use a Developer PowerShell or run `vcvars64.bat` first. |
| `No CMAKE_CXX_COMPILER could be found` | CMake cannot find a compiler | Install `VC.Tools.x86.x64`, or configure from a developer prompt. |
| `MSB1009: Project file does not exist` | The preset was not configured, or the build directory was removed | Run the matching `cmake --preset` first. |
| `error C1083: Cannot open include file: 'QtWidgets/...'` | Qt was not found or the wrong kit is configured | Set `CMAKE_PREFIX_PATH` to the MSVC kit and delete the stale build directory. |
| `LNK2019: unresolved external symbol ... Qt6...` | Qt libraries are missing, or a MinGW kit is mixed with MSVC | Use the `msvc2022_64` kit and relink through the imported Qt targets. |
| `LNK2038: mismatch detected for 'RuntimeLibrary'` | One target uses `/MT` while Qt or another target uses `/MD` | Keep the project's dynamic CRT setting; do not add `/MT` to targets. |
| `LNK1112: module machine type 'x86' conflicts with target machine type 'x64'` | An x86 library is linked into an x64 build | Use x64 Qt and x64 third-party libraries; configure with `-A x64`. |
| `error C1021: invalid preprocessor command` | A comment line begins with `#` | Use `//` for comments. |
| `error C2065: undeclared identifier` after a Qt upgrade | Stale generated MOC/RCC files | Delete the build directory and reconfigure. |
| `The imported target "Qt6::syncqt" references ... but this file does not exist` | The Qt kit is incomplete or was partially removed | Reinstall the same Qt kit; do not edit Qt's CMake files. |
| `warning MSB8029: ... cannot reside under the Temporary directory` | The build directory is under `%TEMP%` | Build under the project's `build/` directory instead. |
| `CMake Error: could not find any instance of Visual Studio` | The Visual Studio generator is unavailable | Install VS 2022 with the C++ workload, or use Ninja + MSVC. |

For non-MSVC build errors, see [CMake build system](CMAKE_SETUP.md).

## 14. Qt compiler compatibility problems

Qt binaries are compiler- and architecture-specific. The common failures:

| Problem | Detection | Fix |
| --- | --- | --- |
| MinGW Qt with MSVC | Kit directory contains `mingw_64`, or `QMAKE_XSPEC` is not `win32-msvc` | Install the `msvc2022_64` kit. |
| x86 Qt with x64 build | `dumpbin /headers Qt6Core.dll` reports `14C machine (x86)` | Use the 64-bit kit. |
| Debug build with release Qt | Link errors for `Qt6Cored.lib`, or runtime DLL mismatch | Install both debug and release libraries; use the Debug preset. |
| Qt built with a different MSVC ABI | Linker errors or crashes at startup | Use the Qt kit matching your MSVC toolset; do not mix 2019 and 2022 kits. |
| Incomplete Qt kit | `syncqt.exe`, `windeployqt.exe`, or `qtpaths.exe` missing | Reinstall the same kit; verify all host tools exist. |
| Qt found, but wrong version | Configure prints an unexpected version | Check `CMAKE_PREFIX_PATH`; delete the CMake cache and reconfigure. |

Verify the architecture of a Qt DLL with `dumpbin`:

```powershell
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"

cmd /c "`"$vcvars`" >nul && dumpbin /headers `"C:\Qt\6.8.3\msvc2022_64\bin\Qt6Core.dll`" | findstr /C:machine"
```

Expected: `8664 machine (x64)`.

## 15. Troubleshooting missing Windows SDK components

If configuration fails because Windows headers or libraries are missing:

1. List the installed SDK versions:

   ```powershell
   Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\Include" -Directory |
       Select-Object -ExpandProperty Name
   Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\Lib" -Directory |
       Select-Object -ExpandProperty Name
   ```

2. Check the SDK component through `vswhere`:

   ```powershell
   $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
   & $vswhere -all -products * `
       -requires Microsoft.VisualStudio.Component.Windows10SDK.19041 `
       -property installationPath
   ```

3. If nothing is installed, add a Windows 10 or 11 SDK in the Visual Studio
   Installer under **Individual components**. A typical component ID is
   `Microsoft.VisualStudio.Component.Windows11SDK.22621`.

4. If an SDK is installed but not selected, pin it explicitly:

   ```powershell
   cmake --preset windows-msvc-debug -DCMAKE_SYSTEM_VERSION=10.0.19041.0
   ```

5. Confirm `rc.exe` is available after initializing the environment:

   ```powershell
   cmd /c "`"$vcvars`" >nul && where rc"
   ```

Do not install SDKs or workloads silently. Report the missing component and
install it explicitly through the Visual Studio Installer.

## Architecture

Keymist targets **x64** on Windows. The presets set the generator architecture:

```json
"generator": "Visual Studio 17 2022",
"architecture": "x64"
```

The Visual Studio generator therefore produces x64 projects by default; do not
add `-A Win32`. Verify the produced executable:

```powershell
cmd /c "`"$vcvars`" >nul && dumpbin /headers build\windows-msvc-debug\bin\Debug\keymist.exe | findstr /C:machine"
```

Expected: `8664 machine (x64)`. Keep MSVC, Qt, CMake, and future third-party
libraries on the same architecture.

## Runtime library strategy

Keymist uses the **dynamic** MSVC runtime, selected explicitly in the root
`CMakeLists.txt`:

```cmake
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()
```

| Configuration | Runtime flag | MSVC runtime DLLs |
| --- | --- | --- |
| Debug | `/MDd` | `MSVCP140D.dll`, `VCRUNTIME140D.dll`, `ucrtbased.dll` |
| Release, RelWithDebInfo, MinSizeRel | `/MD` | `VCRUNTIME140.dll` and the UCRT (plus `MSVCP140.dll` when the C++ standard library is used) |

This matches the Qt 6 MSVC binaries and is the only safe choice for future
FFmpeg binaries, which are normally built against the dynamic CRT. Static CRT
(`/MT`) is not supported. Multi-config generators apply the setting per
configuration automatically.

The release CRT is part of the Microsoft Visual C++ Redistributable and is
present on most Windows systems; a deployment may include the redistributable
or rely on the system copy. Debug CRT DLLs are not redistributable, so Debug
builds are for development only.

## Debugging and diagnostics

- Debug builds generate a full PDB (`keymist.pdb`) next to the executable and
  use `ProgramDatabase` debug information.
- Release builds omit symbols by default. Use `RelWithDebInfo` when you need
  optimized code with symbols.
- The Visual Studio debugger can open the generated `.sln` in
  `build/windows-msvc-debug` and start `keymist` directly.
- Warnings are enabled with `/W4` but are not errors (`/WX` is deliberately
  absent), so a new warning does not break the build.
- CMake reports the selected compiler, Qt version, and missing components
  during configure; read those lines before the build output.
- `dumpbin /dependents` shows which Qt and CRT DLLs an executable needs.

## Windows runtime deployment preparation

Qt DLLs are not copied into the repository and are not copied next to the
executable by the build. For local runs, add the Qt `bin` directory to `PATH`.

For a deployable folder, use `windeployqt` from the same Qt kit. It copies the
required Qt DLLs and plugins next to the executable:

```powershell
C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe `
    --release --no-translations `
    .\build\windows-msvc-release\bin\Release\keymist.exe
```

Verified payload for the Release build with Qt 6.8.3 (names may vary slightly
between Qt versions):

```text
Qt6Core.dll
Qt6Gui.dll
Qt6Widgets.dll
Qt6Network.dll            (pulled in by windeployqt's TLS/network plugins)
D3Dcompiler_47.dll
platforms\qwindows.dll
styles\qmodernwindowsstyle.dll
imageformats\
generic\
networkinformation\
tls\
```

Deployment notes:

- **Platform plugin is mandatory.** Without `platforms\qwindows.dll`, the
  application exits with `could not find or load the Qt platform plugin
  "windows"`.
- **Debug and Release differ.** A Debug build needs the `d` DLLs and
  `platforms\qwindowsd.dll`; run `windeployqt --debug` on the Debug executable.
  Never ship Debug binaries.
- **Styles and image formats** are optional for the minimal window but are
  required once the editor uses icons, themes, or image loading.
- **Translations** are optional. The verification kit was installed without
  `qttranslations`, so `windeployqt` warned about missing `catalogs.json`; a
  normal Qt installation includes them.
- **FFmpeg (future).** FFmpeg DLLs are not part of Qt and must be deployed
  separately next to the executable, using the same architecture and CRT
  (`/MD`). Do not add them to the repository.
- **Installer and packaging** are out of scope for 0.1.0. `windeployqt` only
  prepares a folder; it does not build an installer.
