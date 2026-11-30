# Debug and Release build configurations

Keymist uses two primary build configurations:

- **Debug** for development, debugging, and troubleshooting.
- **Release** for normal application use and distribution.

Both configurations use C++20, Qt 6 Widgets, and the same target-based warning
and conformance settings. They differ in optimization, debug information, and
runtime checks. Every configuration gets its own build directory under
`build/`, so Debug and Release never overwrite each other's generated files.

The MSVC Debug and Release configurations in this document were configured,
built, tested, and started on Windows. The GCC and Clang configurations are
prepared and statically reviewed but were **not executed**, because the
preparation environment has no Linux distribution or Linux compiler. See
[Verification status](#verification-status) for the exact split.

## 1. Difference between Debug and Release

| Aspect | Debug | Release |
| --- | --- | --- |
| Optimization | Disabled (`/Od`, compiler default `-O0`) | Optimized (`/O2`, `-O2`) |
| Debug symbols | Full (`/Zi` + PDB, `-g`) | None by default |
| Runtime checks | CMake's Debug defaults, including `/RTC1` on MSVC | Standard runtime behavior |
| `NDEBUG` | Not defined | Defined |
| Assertions | Active | Disabled by `NDEBUG` |
| Binary size | Larger | Smaller |
| Execution speed | Slower | Faster |
| Intended use | Editing, breakpoints, stack traces | Normal use, performance checks, distribution |
| Build directory | `build/<preset>` | `build/<preset>` |

`RelWithDebInfo` is also available for crash diagnosis: it keeps optimization
and debug symbols without the Debug runtime checks. `MinSizeRel` is available
from CMake but has no preset and is not a normal Keymist configuration.

## 2. When to use each configuration

Use **Debug** when you need to:

- set breakpoints and inspect variables;
- read complete stack traces;
- work on new code where correctness matters more than speed;
- run the C++20 check with assertions enabled;
- reproduce a problem that disappears under optimization.

Use **Release** when you need to:

- run the application normally;
- measure realistic performance;
- check behavior with `NDEBUG` and optimized code;
- prepare a build for other users.

Do not use Release to debug a crash unless you have also built
`RelWithDebInfo`. Release deliberately has no PDB and no `-g` output.

## 3. MSVC Debug settings

The Visual Studio generator is multi-config, so the configuration is selected
at build time with `--config Debug`.

| Setting | Value | Source |
| --- | --- | --- |
| Optimization | `/Od` | CMake Debug default |
| Inline expansion | `/Ob0` | CMake Debug default |
| Debug information | `/Zi`, linker `/DEBUG`, PDB | CMake Debug default |
| Runtime checks | `/RTC1` | CMake Debug default |
| Runtime library | `/MDd` (`MultiThreadedDebugDLL`) | Project-wide `CMAKE_MSVC_RUNTIME_LIBRARY` |
| Warning level | `/W4` | `keymist_compile_options` |
| Conformance | `/permissive-`, `/Zc:__cplusplus` | `keymist_compile_options` |
| Language standard | `/std:c++20` | Global `CMAKE_CXX_STANDARD 20` |
| Warnings as errors | Not enabled | Project policy |

The generated Debug project was inspected and contains `Optimization=Disabled`,
`DebugInformationFormat=ProgramDatabase`, `RuntimeLibrary=MultiThreadedDebugDLL`,
`WarningLevel=Level4`, `ConformanceMode=true`, and `LanguageStandard=stdcpp20`.

`/RTC1` is CMake's standard Debug runtime check. Keymist does not add further
global runtime checks; a target that cannot tolerate `/RTC1` can override its
own Debug flags.

## 4. MSVC Release settings

| Setting | Value | Source |
| --- | --- | --- |
| Optimization | `/O2` (`MaxSpeed`) | CMake Release default |
| Inline expansion | `/Ob2` | CMake Release default |
| Debug information | None by default | CMake Release default |
| `NDEBUG` | Defined | CMake Release default |
| Runtime library | `/MD` (`MultiThreadedDLL`) | Project-wide `CMAKE_MSVC_RUNTIME_LIBRARY` |
| Warning level | `/W4` | `keymist_compile_options` |
| Conformance | `/permissive-`, `/Zc:__cplusplus` | `keymist_compile_options` |
| Language standard | `/std:c++20` | Global `CMAKE_CXX_STANDARD 20` |
| Link-time optimization | Not enabled | Deliberate; not measured |
| Warnings as errors | Not enabled | Project policy |

Release intentionally does not add `/Zi`. If you need symbols for crash
diagnosis, use `RelWithDebInfo` instead of adding debug information to Release.

## 5. GCC and Clang Debug settings

The Linux presets use Ninja, a single-config generator, so the configuration is
selected at configure time with `CMAKE_BUILD_TYPE=Debug`.

| Setting | Value | Source |
| --- | --- | --- |
| Optimization | `-O0` (compiler default) | No project-level optimization flag |
| Debug information | `-g` | CMake Debug default |
| Warnings | `-Wall -Wextra -Wpedantic` | `keymist_compile_options` |
| Language standard | `-std=c++20` | `CMAKE_CXX_EXTENSIONS OFF` |
| Warnings as errors | Not enabled | Project policy |
| Runtime checks | None added by Keymist | Deliberate |

CMake's GCC/Clang Debug configuration supplies `-g`; neither compiler optimizes
at `-O0` unless another flag changes it. Keymist does not add `-O0` explicitly
because that would override a developer's deliberate choice and because the
compiler default already matches the requirement.

## 6. GCC and Clang Release settings

| Setting | Value | Source |
| --- | --- | --- |
| Optimization | `-O2` | `cmake/CompilerSettings.cmake` |
| `NDEBUG` | Defined | CMake Release default |
| Debug information | None | CMake Release default |
| Warnings | `-Wall -Wextra -Wpedantic` | `keymist_compile_options` |
| Language standard | `-std=c++20` | `CMAKE_CXX_EXTENSIONS OFF` |
| Link-time optimization | Not enabled | Deliberate; not measured |
| Fast math | Not enabled | Correctness over speculative speed |
| Warnings as errors | Not enabled | Project policy |

CMake normally uses `-O3` for GCC and Clang Release builds.
`cmake/CompilerSettings.cmake` replaces `-O3` with `-O2` in
`CMAKE_CXX_FLAGS_RELEASE`, preserving any other flags. Keymist standardizes on
`-O2` to avoid the extra code size and compile time of `-O3` without giving up
normal release optimization.

`RelWithDebInfo` keeps CMake's `-O2 -g -DNDEBUG`; it is not rewritten to
Release settings.

## 7. Multi-config versus single-config generators

| Generator | Kind | Configuration selection | Output location |
| --- | --- | --- | --- |
| Visual Studio 17 2022 | Multi-config | `--config Debug` or `--config Release` | `bin/Debug`, `bin/Release` |
| Ninja | Single-config | `CMAKE_BUILD_TYPE` at configure time | `bin/` |
| Unix Makefiles | Single-config | `CMAKE_BUILD_TYPE` at configure time | `bin/` |

`CMAKE_BUILD_TYPE` is ignored by multi-config generators. `CMAKE_CONFIGURATION_TYPES`
is normally empty for single-config generators. Keymist handles both:

- The root `CMakeLists.txt` defaults `CMAKE_BUILD_TYPE` to `Debug` only when it
  is empty **and** no configuration types are defined.
- The presets set `CMAKE_BUILD_TYPE` only for Ninja-based Linux presets.
- The Windows presets leave `CMAKE_BUILD_TYPE` unset and use `--config` through
  the build and test presets.
- The sanitizer options reject multi-config generators, because a sanitizer
  build must know its configuration at configure time.

Do not try to switch an existing single-config build directory from Debug to
Release by changing `CMAKE_BUILD_TYPE` in the cache alone. Configure a separate
directory, or delete the old one. Compiler and generator choices are cached too.

## 8. How to configure each build

Configure once per configuration, then build whenever sources change.

### Windows MSVC

From a Visual Studio 2022 developer prompt:

```powershell
$env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"

cmake --preset windows-msvc-debug
cmake --preset windows-msvc-release
```

Both presets use the Visual Studio 17 2022 x64 generator. The configuration is
chosen when building, not when configuring.

### Linux GCC

```bash
export CMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64   # only if not system-wide

cmake --preset linux-gcc-debug
cmake --preset linux-gcc-release
```

### Linux Clang (optional)

```bash
export CMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64   # only if not system-wide

cmake --preset linux-clang-debug
cmake --preset linux-clang-release
```

The Clang presets require `clang++` on `PATH` and were not executed in the
preparation environment. Use the distribution's default libstdc++; do not mix
libc++ with distribution Qt packages.

### Manual configuration

Use a separate directory for each generator, compiler, and build type:

```powershell
# Windows, Ninja, Debug, no Qt application
cmake -S . -B build/ninja-debug -G Ninja `
    -DCMAKE_BUILD_TYPE=Debug `
    -DKEYMIST_BUILD_APP=OFF
```

```bash
# Linux, Ninja, Release
cmake -S . -B build/ninja-release -G Ninja \
    -DCMAKE_BUILD_TYPE=Release
```

```bash
# Linux, Unix Makefiles, Debug
cmake -S . -B build/makefiles-debug -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Debug
```

## 9. How to build each configuration

```powershell
cmake --build --preset windows-msvc-debug
cmake --build --preset windows-msvc-release
```

```bash
cmake --build --preset linux-gcc-debug
cmake --build --preset linux-gcc-release
```

```bash
# Clang, only when clang++ is installed
cmake --build --preset linux-clang-debug
cmake --build --preset linux-clang-release
```

Artifacts:

| Configuration | Windows | Linux |
| --- | --- | --- |
| Debug | `build/windows-msvc-debug/bin/Debug/keymist.exe` | `build/linux-gcc-debug/bin/keymist` |
| Release | `build/windows-msvc-release/bin/Release/keymist.exe` | `build/linux-gcc-release/bin/keymist` |

The C++20 check is placed next to the application as
`keymist_cpp20_check.exe` on Windows and `keymist_cpp20_check` on Linux.

On a low-memory machine, limit parallel compilation instead of using every
core:

```powershell
cmake --build --preset windows-msvc-debug --parallel 2
```

```bash
cmake --build --preset linux-gcc-debug --parallel 2
```

## 10. How to run tests

CTest is enabled by default (`KEYMIST_BUILD_TESTS=ON`). Use the matching test
preset so the correct configuration and build directory are selected:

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

To run one test or list the tests without running them:

```powershell
ctest --preset windows-msvc-debug -R cpp20_check --output-on-failure
ctest --preset windows-msvc-debug -N
```

The current suite contains `cpp20_check`. It verifies the C++20 language
standard and reports the compiler, standard library, and optional feature
support. It does not use Qt, so it also runs in `-DKEYMIST_BUILD_APP=OFF`
configurations.

## 11. How to enable optional sanitizers

Sanitizers are **off by default** and are intended for Linux GCC/Clang
development builds. They are enabled with explicit CMake options:

| Option | Default | Effect |
| --- | --- | --- |
| `KEYMIST_ENABLE_ASAN` | `OFF` | Adds AddressSanitizer to compilation and linking |
| `KEYMIST_ENABLE_UBSAN` | `OFF` | Adds UndefinedBehaviorSanitizer to compilation and linking |
| `KEYMIST_ENABLE_DEBUG_DIAGNOSTICS` | `OFF` | Adds Debug-only diagnostics and frame pointers |

### AddressSanitizer

```bash
cmake -S . -B build/linux-gcc-asan -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DKEYMIST_ENABLE_ASAN=ON
cmake --build build/linux-gcc-asan
ctest --test-dir build/linux-gcc-asan --output-on-failure
```

### UndefinedBehaviorSanitizer

```bash
cmake -S . -B build/linux-gcc-ubsan -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DKEYMIST_ENABLE_UBSAN=ON
cmake --build build/linux-gcc-ubsan
ctest --test-dir build/linux-gcc-ubsan --output-on-failure
```

### AddressSanitizer and UndefinedBehaviorSanitizer together

ASan and UBSan are compatible and may be enabled in the same build:

```bash
cmake -S . -B build/linux-gcc-asan-ubsan -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DKEYMIST_ENABLE_ASAN=ON \
    -DKEYMIST_ENABLE_UBSAN=ON
cmake --build build/linux-gcc-asan-ubsan
ctest --test-dir build/linux-gcc-asan-ubsan --output-on-failure
```

With Clang, use `-DCMAKE_CXX_COMPILER=clang++` and a separate directory.

Useful runtime settings:

```bash
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 \
UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
ctest --test-dir build/linux-gcc-asan-ubsan --output-on-failure
```

### Sanitizer limitations

- Supported only with GCC or Clang using the GNU frontend. The options stop
  configuration with a clear error under MSVC and clang-cl.
- Require a single-config generator (`Ninja` or `Unix Makefiles`). The options
  reject multi-config generators such as Visual Studio.
- Allowed only in `Debug` or `RelWithDebInfo`. `Release` and `MinSizeRel` are
  rejected because sanitizers are development tools.
- ASan increases memory use and slows execution. Do not use it for normal
  development on low-memory machines.
- Qt and system libraries are not instrumented. Leak reports may point at
  third-party code; fix or suppress only after checking the stack trace.
- ThreadSanitizer is not provided. It conflicts with ASan and Keymist has no
  current threading requirement that justifies it.
- Sanitizer builds were **not executed** in the preparation environment. The
  MSVC rejection path was verified; the GCC/Clang path is prepared.

### Debug diagnostics

`KEYMIST_ENABLE_DEBUG_DIAGNOSTICS=ON` adds:

- MSVC: `/diagnostics:caret` in Debug only, for clearer compiler messages.
- GCC/Clang: `-fno-omit-frame-pointer` and `-fdiagnostics-show-option` in Debug
  only, for better stack traces and warning attribution.

It does not change Release output and is not required for normal builds.

```bash
cmake -S . -B build/linux-gcc-diag -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DKEYMIST_ENABLE_DEBUG_DIAGNOSTICS=ON
```

## 12. How to troubleshoot configuration errors

| Symptom | Cause | Solution |
| --- | --- | --- |
| Debug and Release binaries overwrite each other | Both configurations share one build directory | Use the provided presets, or configure separate directories per configuration. |
| `CMAKE_BUILD_TYPE` seems ignored | A multi-config generator is in use | Pass `--config Debug` or `--config Release`; the presets already do this. |
| Changing `CMAKE_BUILD_TYPE` does not change flags | The build directory was configured earlier and the cache still has old values | Delete the build directory and configure again. |
| CMake uses the wrong compiler | The compiler is cached in `CMakeCache.txt` | Delete the build directory; select the compiler with `CMAKE_CXX_COMPILER` at configure time. |
| `Sanitizers are supported only with GCC or Clang` | `KEYMIST_ENABLE_ASAN` or `KEYMIST_ENABLE_UBSAN` was enabled with MSVC or clang-cl | Use a Linux GCC/Clang build or disable the sanitizer options. |
| `Sanitizers require a single-config generator` | A Visual Studio or other multi-config generator was used | Use Ninja or Unix Makefiles in a separate directory. |
| `Sanitizers are development tools and are not applied to Release` | A sanitizer option was combined with Release or MinSizeRel | Configure `Debug` or `RelWithDebInfo`. |
| Release still uses `-O3` | A global `CMAKE_CXX_FLAGS` or a toolchain file added it, or the build directory is stale | Remove `-O3` from global flags; delete and reconfigure the build directory. |
| Debug build is slow or uses too much memory | Debug has no optimization and keeps symbols | Build only the target you need and limit parallelism with `--parallel 2`. |
| No PDB next to the Release executable | Release does not generate debug information by design | Build `RelWithDebInfo` when you need symbols. |
| Debugger cannot find sources | The build tree was moved or the PDB is stale | Rebuild in place; keep the executable and PDB together. |
| Qt debug DLLs are missing at startup | The Qt `bin` directory is not on `PATH` | Add it to `PATH`, or run `windeployqt --debug` on the Debug executable. |
| Application loads the wrong Qt DLLs | A Debug executable found Release Qt DLLs, or the reverse | Put the matching Qt kit on `PATH`; Debug uses `Qt6Cored.dll`, Release uses `Qt6Core.dll`. |
| Warnings stop the build | Someone added `/WX` or `-Werror` | Remove it; Keymist keeps warnings visible but never global errors. |

## 13. How to inspect compiler flags

### CMake cache

```powershell
cmake -LA -N build/windows-msvc-debug | Select-String "CMAKE_CXX_FLAGS|CMAKE_BUILD_TYPE|CMAKE_MSVC_RUNTIME_LIBRARY"
```

```bash
cmake -LA -N build/linux-gcc-release | grep -E "CMAKE_CXX_FLAGS|CMAKE_BUILD_TYPE"
```

### Ninja

The generated `build.ninja` contains the exact compile and link lines:

```bash
grep -n "FLAGS =" build/linux-gcc-debug/build.ninja | head
```

Ask Ninja to print the commands it would run:

```bash
ninja -C build/linux-gcc-debug -t commands
```

### Unix Makefiles

```bash
cmake --build build/makefiles-debug --verbose
```

or:

```bash
make -C build/makefiles-debug VERBOSE=1
```

### Visual Studio

Inspect the generated project file:

```powershell
Select-String -Path build/windows-msvc-debug/src/app/keymist.vcxproj `
    -Pattern "Optimization|DebugInformationFormat|RuntimeLibrary|WarningLevel|LanguageStandard"
```

The project is XML. `Optimization=Disabled`, `DebugInformationFormat=ProgramDatabase`,
and `RuntimeLibrary=MultiThreadedDebugDLL` confirm Debug; `Optimization=MaxSpeed`,
`RuntimeLibrary=MultiThreadedDLL`, and `NDEBUG` confirm Release.

Check debug information in the executable:

```powershell
dumpbin /headers build/windows-msvc-debug/bin/Debug/keymist.exe |
    Select-String "Format: RSDS|pdb"
```

### Compile commands

`CMAKE_EXPORT_COMPILE_COMMANDS` is enabled, so single-config builds write
`compile_commands.json` into the build directory:

```bash
grep -m1 '"command"' build/linux-gcc-debug/compile_commands.json
```

The file is intended for clangd and other tooling; do not commit it. The Visual
Studio generator does not produce it.

## MSVC runtime library strategy

Keymist selects the dynamic C++ runtime globally in the root `CMakeLists.txt`:

```cmake
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()
```

| Configuration | Runtime | Macro |
| --- | --- | --- |
| Debug | `/MDd` | `MultiThreadedDebugDLL` |
| Release | `/MD` | `MultiThreadedDLL` |
| RelWithDebInfo | `/MD` | `MultiThreadedDLL` |
| MinSizeRel | `/MD` | `MultiThreadedDLL` |

Reasons:

- The Qt 6 MSVC binaries use the dynamic CRT. Mixing Qt with `/MT` risks
  separate heaps and allocator mismatches.
- Future FFmpeg binaries are expected to use the same dynamic runtime.
- A single global setting prevents individual targets from silently switching
  runtime and creating ABI problems.
- The setting is applied before targets are created and is inherited by every
  Keymist target.

Do not override the runtime per target unless a third-party dependency
documents a different requirement. GCC and Clang use the platform C++ runtime
(libstdc++ by default on Linux), which matches distribution Qt builds.

## Debug symbols and crash diagnosis

- MSVC Debug generates a PDB with `/Zi` and the linker's `/DEBUG`. The PDB was
  verified next to `keymist.exe`, and `dumpbin /headers` shows an RSDS entry
  pointing at `keymist.pdb`.
- GCC and Clang Debug use `-g`. Symbols stay in the executable; Keymist does not
  strip development builds.
- Release has no PDB and no `-g` by design. Use `RelWithDebInfo` for a build that
  is optimized but still debuggable.
- Keep the executable and its PDB together. Moving one without the other breaks
  source-level debugging.
- Qt Debug binaries use the `d`-suffixed DLLs (`Qt6Cored.dll`, `Qt6Guid.dll`,
  `Qt6Widgetsd.dll`). Release uses the unsuffixed DLLs. Mixing them can crash at
  startup.

### Debugging with GDB and LLDB

The Linux Debug and `RelWithDebInfo` builds keep symbols, so GDB and LLDB can
show source lines and stack frames:

```bash
gdb --args ./build/linux-gcc-debug/bin/keymist
```

```bash
lldb ./build/linux-clang-debug/bin/keymist
```

Inside the debugger, `run`, `bt`, `frame`, and `info locals` work against the
Keymist sources. Qt pretty-printers are optional and are not part of the
project; the default debugger output is already useful without them.

For a headless session, set `QT_QPA_PLATFORM=offscreen` before starting the
application. On Windows, open the generated `.sln` or launch the Debug
executable from Visual Studio; the PDB in `bin/Debug` supplies the symbols.

## Memory and performance considerations

Keymist targets low-end, mid-range, and higher-end PCs, so the default build
must stay practical on modest hardware.

- Debug uses no optimization and keeps symbols; this is expected and should not
  be used for performance conclusions.
- Release uses `-O2`/`/O2`. Keymist does not enable `-O3`, `-Ofast`, fast-math,
  LTO, or PGO. Those change performance and binary size and need measurement
  before adoption.
- Build presets do not force a job count. Ninja uses available cores by default;
  on a low-memory machine use `--parallel 2` or set
  `CMAKE_BUILD_PARALLEL_LEVEL=2`.
- Build Debug and Release sequentially on constrained machines. Separate build
  directories let both exist, but they do not need to compile at the same time.
- Sanitizer builds use more memory than normal Debug builds and should be
  reserved for targeted testing.
- No benchmark numbers are claimed here because none were measured for this
  task.

## Verification status

| Item | Status |
| --- | --- |
| Windows MSVC Debug configure, build, test | Verified |
| Windows MSVC Release configure, build, test | Verified |
| Debug flags `/Od`, `/Zi`, `/MDd`, `/W4`, `/permissive-`, `/std:c++20` | Verified in generated project and Ninja flags |
| Release flags `/O2`, `/Ob2`, `/DNDEBUG`, `/MD` | Verified in generated project and Ninja flags |
| Debug PDB generation | Verified (`keymist.pdb`, RSDS entry) |
| Release has no PDB by design | Verified |
| Debug and Release application startup | Verified with Qt 6.8.3 (offscreen platform) |
| Debug uses Qt `d` DLLs; Release uses release DLLs | Verified with `dumpbin /dependents` |
| Sanitizer options reject MSVC | Verified |
| Debug diagnostics apply to Debug only | Verified with Ninja and Visual Studio generators |
| Linux GCC Debug/Release configure, build, test | Not executed; prepared |
| Linux Clang Debug/Release configure, build, test | Not executed; prepared |
| GCC/Clang `-O2` Release normalization | Logic reviewed and simulated; not executed with GCC/Clang |
| GCC/Clang sanitizer builds | Not executed; prepared |
| Linux Qt discovery, linking, and startup | Not executed; prepared |

## Related documentation

- [CMake build system](CMAKE_SETUP.md) — presets, options, and general CMake layout.
- [Building from source](building.md) — prerequisites and first build.
- [MSVC Windows setup](MSVC_WINDOWS_SETUP.md) — Visual Studio, SDK, and MSVC diagnostics.
- [Linux toolchain setup](LINUX_TOOLCHAIN_SETUP.md) — GCC/Clang packages and distribution commands.
- [Qt 6 Widgets setup](QT6_SETUP.md) — Qt installation, discovery, and deployment.
- [C++20 setup and verification](CPP20_SETUP.md) — compiler requirements and the C++20 check.
