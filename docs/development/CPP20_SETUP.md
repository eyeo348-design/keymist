# C++20 setup and verification

Keymist is written in C++20 and builds with CMake 3.21 or newer on Windows and
Linux. This document describes how the standard is enforced, which compilers
are supported, how to build and run the C++20 verification program, and how to
work around standard library differences.

## Standard enforcement

- `CMAKE_CXX_STANDARD` is set to `20`, `CMAKE_CXX_STANDARD_REQUIRED` to `ON`,
  and `CMAKE_CXX_EXTENSIONS` to `OFF`. CMake fails instead of falling back to
  C++17 or another older standard.
- Every target links the `keymist_compile_options` interface target, which
  requires the `cxx_std_20` compile feature. This keeps new targets on C++20
  even if the global setting is ever changed.
- MSVC receives `/Zc:__cplusplus` so `__cplusplus` reports `202002` rather than
  the legacy `199711`.
- Unknown compilers and versions below the supported minimums stop
  configuration with an explicit error. There is no silent fallback.

Compiler validation lives in `cmake/CompilerSettings.cmake`; the global build
settings are in the root `CMakeLists.txt`.

## Supported compilers

| Compiler | Minimum | Notes |
| --- | --- | --- |
| MSVC | 19.30 (Visual Studio 2022 17.0) | `/W4`, `/permissive-`, `/Zc:__cplusplus`. Verified with 19.44.35230. |
| GCC | 11.0 | `-Wall -Wextra -Wpedantic`. `std::format` requires GCC 13 or newer. |
| Clang | 14.0 | `-Wall -Wextra -Wpedantic`. Library features come from the configured libstdc++ or libc++. |

Notes:

- clang-cl is recognized as Clang with the MSVC frontend and receives `/W4`,
  but it is not part of the verified compiler matrix.
- MinGW-w64 reports `GNU` and may work, but it is not part of the verified
  matrix. MSVC is the supported Windows compiler.
- AppleClang and other compiler families are rejected deliberately; macOS is
  not a target platform.

Warnings are enabled through `keymist_compile_options` and are not treated as
errors. Do not add global warning suppressions; fix the warning or raise it in
review instead.

## Verify compiler availability

### Windows

Run these commands in a Visual Studio 2022 developer prompt so that the MSVC
environment is initialized:

```powershell
cl
clang++ --version    # only if LLVM is installed
g++ --version        # only if MinGW/MSYS2 is installed
cmake --version
ninja --version      # optional
```

### Linux

```bash
g++ --version
clang++ --version    # only if Clang is installed
cmake --version
ninja --version      # optional
```

CMake prints the selected compiler and version during configuration:

```text
-- Keymist compiler: MSVC 19.44.35230.0 (C++20)
```

## Configure and build

Building the application requires Qt 6.5 or newer with Widgets. The C++20
verification program does not use Qt and can be built without it.

The [CMake build system](CMAKE_SETUP.md) documents the supported presets; the
commands below configure manually, which is useful for a non-default generator
or compiler.

### Windows (Ninja, application plus checks)

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug `
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build
```

### Windows (Visual Studio generator)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Debug
```

### Linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
```

### Toolchain-only configuration (no Qt)

Use this to verify the compiler, standard, and checks on a machine that does
not have Qt:

```powershell
cmake -S . -B build-toolchain -G Ninja -DCMAKE_BUILD_TYPE=Debug `
    -DKEYMIST_BUILD_APP=OFF
cmake --build build-toolchain
```

```bash
cmake -S . -B build-toolchain -DCMAKE_BUILD_TYPE=Debug -DKEYMIST_BUILD_APP=OFF
cmake --build build-toolchain -j
```

`KEYMIST_BUILD_APP` defaults to `ON`. When it is `OFF`, Qt is not searched and
only the verification executable is built.

### Release builds

For single-config generators (Ninja, Makefiles), configure a separate build
directory with `-DCMAKE_BUILD_TYPE=Release`. For multi-config generators, pass
`--config Release` to `cmake --build` instead.

## Run the C++20 verification program

The executable is written to `build/bin/` (single-config) or
`build/bin/<Config>/` (multi-config).

```powershell
.\build\bin\keymist_cpp20_check.exe
```

```bash
./build/bin/keymist_cpp20_check
```

Or through CTest:

```powershell
ctest --test-dir build --output-on-failure
```

Example output from MSVC 19.44.35230:

```text
Keymist C++20 environment check

  compiler          : MSVC 1944 (build 194435230)
  standard library  : Microsoft STL
  __cplusplus       : 202002
  _MSVC_LANG        : 202002

  concepts          : OK
  std::span         : OK
  std::filesystem   : OK
  std::ranges       : OK
  std::jthread      : OK
  std::format       : OK

Required C++20 features verified.
```

Exit codes:

- `0` — concepts, `std::span`, `std::filesystem`, and `std::ranges` work, and
  compilation proved C++20 is active. Optional features may be unavailable.
- `1` — a required feature failed its runtime check.

A missing optional feature prints `unavailable` and does not fail the run.

## What the check verifies

| Feature | How it is verified |
| --- | --- |
| Concepts | `Numeric` concept with constrained function and `static_assert`. |
| `std::span` | `constexpr` span over `std::array`, checked with `static_assert`. |
| `std::filesystem` | Path composition and `current_path` with `std::error_code`. |
| `std::ranges` | `std::ranges::sort`, `equal`, `views::iota`, `filter`, `transform`. |
| `std::jthread` | Thread runs and is joined by the destructor; `stop_token` accepted. |
| `std::format` | Format string composed and compared, when the library provides it. |

The program also fails compilation with an explicit message if the selected
language standard is older than C++20.

Optional features are detected with the standard feature-test macros
(`__cpp_lib_format`, `__cpp_lib_jthread`) rather than assumed from the compiler
version.

## Known standard library limitations

- **`std::format`:** libstdc++ added it in GCC 13. GCC 11 and 12 report it as
  unavailable. Keymist does not add a formatting library to work around this;
  the limitation is documented and reported by the check.
- **`std::jthread`:** available in the Microsoft STL and in libstdc++ 11 and
  newer. Older libc++ releases may not provide it.
- **Clang:** the compiler version does not describe the standard library.
  Clang uses the libstdc++ or libc++ installed on the system, so feature
  availability must be checked rather than inferred.
- **MSVC and `__cplusplus`:** without `/Zc:__cplusplus`, MSVC reports
  `199711`. The project enables the flag for every target that links
  `keymist_compile_options`, and the check also accepts `_MSVC_LANG`.
- **Ranges:** GCC 11 supports the ranges facilities used here, but later
  releases contain fixes and additional views. The check covers representative
  usage, not the entire `<ranges>` library.

## Formatting

C++ sources follow `.clang-format` (LLVM base, four-space indentation, Allman
braces for declarations and control statements, inline lambda bodies, 100
column soft limit, pointers and references bound to the name). Formatting is
not enforced by the build; apply clang-format to files you change:

```bash
clang-format -i path/to/file.cpp path/to/file.h
```

Do not reformat unrelated files in the same change.

## Troubleshooting

- **"Unsupported C++ compiler ..." during configuration:** the selected
  compiler is not MSVC, GCC, or Clang. Set `CMAKE_CXX_COMPILER` to a supported
  compiler or use a developer prompt with the intended toolchain.
- **"Unsupported ... version ..." during configuration:** the compiler is too
  old for C++20 support. Upgrade it; the project will not fall back to C++17.
- **CMake selects the wrong compiler:** delete the build directory and
  reconfigure. On Windows, configure from a developer prompt; on Linux, set
  `-DCMAKE_CXX_COMPILER=/usr/bin/g++-13` (or similar).
- **`__cplusplus` shows `199711`:** the target does not link
  `keymist_compile_options`. Add the link, or verify that `/Zc:__cplusplus` is
  present in the compile command.
- **`std::format` is unavailable:** expected with GCC 11/12 or some libc++
  versions. This is not a build failure and does not require a new dependency.
- **Qt is not found:** either point `CMAKE_PREFIX_PATH` at the Qt kit, or use
  `-DKEYMIST_BUILD_APP=OFF` to build only the verification program.
- **Stale configuration after changing compilers:** CMake caches the compiler.
  Remove the build directory before reconfiguring.
