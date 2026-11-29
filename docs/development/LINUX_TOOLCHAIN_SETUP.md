# Linux toolchain setup (GCC and Clang)

Keymist targets Linux with **GCC as the primary compiler** and **Clang as an
optional alternative**. Both use the same C++20 source tree and the same Qt 6
Widgets integration as the Windows MSVC build.

> **Verification status:** this guide was prepared on a Windows host that had
> no WSL distribution, no container runtime, and no Linux GCC or Clang.
> The commands below are therefore **prepared and statically reviewed, not
> executed**. Run them on a Linux machine and treat the output as the source of
> truth. The final task report marks every item accordingly.

## 1. Supported Linux distributions

The project is distribution-independent. The following are the supported and
documented targets, all on x86_64:

| Distribution | Tested here | Package manager |
| --- | --- | --- |
| Ubuntu 22.04 LTS / 24.04 LTS | No | `apt` |
| Debian 12 / 13 | No | `apt` |
| Fedora 40 / 41 | No | `dnf` |
| Arch Linux (rolling) | No | `pacman` |

Other distributions work when they provide:

- GCC 11 or newer (or Clang 14 or newer);
- CMake 3.21 or newer;
- Ninja (or another CMake generator);
- Qt 6.5 or newer with Core, Gui, and Widgets development files.

Alpine Linux and other musl-based distributions are not currently supported or
tested. Cross-distribution binary compatibility is out of scope for 0.1.0;
build from source on the target distribution.

## 2. GCC installation requirements

| Requirement | Value |
| --- | --- |
| Minimum GCC | 11.0 |
| Enforced in | `cmake/CompilerSettings.cmake` |
| Required executable | `g++` |
| Language standard | C++20 (`-std=c++20`) |

GCC 11 is the minimum because it provides the C++20 language features and
library support Keymist uses. GCC 13 or newer is recommended because
`std::format` is only complete in libstdc++ from GCC 13. The C++20 check
reports `std::format` as unavailable on older libraries without failing the
build.

Verify the compiler:

```bash
g++ --version
g++ -dumpversion
g++ -dumpmachine
```

Expected on a modern x86_64 distribution:

```text
g++ (Ubuntu 13.2.0-23ubuntu4) 13.2.0
13
x86_64-linux-gnu
```

Prove C++20 support directly:

```bash
cat > /tmp/keymist-cpp20.cpp <<'EOF'
#include <concepts>
#include <cstdio>
#include <span>
#include <version>

static_assert(__cplusplus >= 202002L, "C++20 required");

template <std::integral T>
constexpr T twice(T value) { return value + value; }
static_assert(twice(21) == 42);

int main()
{
    int values[3]{1, 2, 3};
    std::span<int> view{values};
    std::printf("__cplusplus=%ld size=%zu\n",
                static_cast<long>(__cplusplus), view.size());
    return view.size() == 3 ? 0 : 1;
}
EOF

g++ -std=c++20 -Wall -Wextra -Wpedantic /tmp/keymist-cpp20.cpp -o /tmp/keymist-cpp20
/tmp/keymist-cpp20
```

Expected:

```text
__cplusplus=202002 size=3
```

## 3. Clang installation requirements

| Requirement | Value |
| --- | --- |
| Minimum Clang | 14.0 |
| Required executable | `clang++` |
| Default standard library | libstdc++ (distribution default) |
| Optional standard library | libc++ (only if deliberately installed) |

Clang is optional. It is detected by CMake from `clang++` on `PATH`; no
absolute path is stored in the project.

Verify the compiler and the standard library it uses:

```bash
clang++ --version
clang++ -v -x c++ -E /dev/null 2>&1 | grep -E "Selected GCC|Target|InstalledDir"
```

The `Selected GCC installation` line shows which libstdc++ Clang uses. On most
distributions that is the system GCC's libstdc++, which is ABI-compatible with
Qt packages built by GCC.

**Standard library guidance:**

- Use the distribution default, **libstdc++**, for Qt builds. Qt packages are
  built against libstdc++, and Clang using libstdc++ is ABI-compatible with
  them.
- Clang with **libc++** is supported only as an experiment. Qt itself is still
  built against libstdc++, and mixing the two standard libraries in one process
  is not supported. Do not use `-stdlib=libc++` for normal Keymist builds.
- Do not install Clang automatically. Install it only when you intend to use
  it.

## 4. CMake installation

Keymist requires **CMake 3.21 or newer**. The Windows verification environment
used CMake 4.4.4; Linux distributions normally provide a suitable version:

- Ubuntu 22.04: CMake 3.22.
- Ubuntu 24.04: CMake 3.28.
- Debian 12: CMake 3.25; Debian 13 ships a newer release.
- Fedora 40/41: CMake 3.28 or newer.
- Arch Linux: current CMake.

Verify:

```bash
cmake --version
cmake --help | grep -A1 "Generators"
```

If the distribution's CMake is too old, install a newer release from the
Kitware APT repository or build it from source. Do not add Python or a pip
dependency to the project.

## 5. Ninja installation

Ninja is the generator used by the Linux presets. It is optional only in the
sense that you can configure manually with Unix Makefiles.

```bash
ninja --version
```

Expected:

```text
1.11.1
```

If Ninja is unavailable, either install it or configure manually with
`-G "Unix Makefiles"`. The presets assume Ninja; they fail with a clear error
if it is missing.

## 6. Qt 6 Widgets development packages

Keymist requires **Qt 6.5 or newer** with:

| Module | Imported target | Purpose |
| --- | --- | --- |
| Qt Core | `Qt6::Core` | Application object, event loop, strings, files |
| Qt Gui | `Qt6::Gui` | Window system integration, high-DPI, fonts |
| Qt Widgets | `Qt6::Widgets` | `QMainWindow`, widgets, layouts |

Distribution package names:

| Distribution | Package |
| --- | --- |
| Ubuntu / Debian | `qt6-base-dev` |
| Fedora | `qt6-qtbase-devel` |
| Arch Linux | `qt6-base` |

The development package provides headers, libraries, CMake config files, and
the `moc`, `rcc`, and `uic` tools. On Debian and Ubuntu, `qt6-base-dev` pulls
the required X11/OpenGL development dependencies; if your installation splits
them, add `libgl1-mesa-dev` and `libxkbcommon-dev`.

**Important:** some distributions ship Qt older than the project minimum. Check
the version before configuring:

```bash
qmake6 -query QT_VERSION 2>/dev/null || qmake -query QT_VERSION
```

If the result is below 6.5, install a newer Qt with the official Qt Online
Installer (see [Qt 6 Widgets setup](QT6_SETUP.md)) or use a newer distribution
release. Do not mix the distribution Qt with a Qt-installer kit in the same
build directory.

## 7. Required build tools

### Mandatory

| Tool | Why |
| --- | --- |
| `g++` (GCC 11+) | Primary compiler |
| `cmake` (3.21+) | Build system |
| `ninja` (or `make`) | Build generator |
| Qt 6.5+ Core/Gui/Widgets development files | Application |
| `binutils` (`ld`, `ar`) | Linking and archives |
| C library development files (`libc6-dev`) | Standard headers and startup files |
| `git` | Obtaining the source |

### Optional

| Tool | Why |
| --- | --- |
| `clang++` (14+) | Alternative compiler |
| `gdb` or `lldb` | Debugging |
| `ccache` | Faster rebuilds |
| `clang-tidy` | Static analysis |
| `valgrind` | Memory diagnostics |
| Sanitizers (ASan/UBSan) | Optional development builds only |

### Future

FFmpeg development packages are **not** required for 0.1.0 and must not be
installed for this task. When media support is added, expect packages such as
`libavformat-dev`, `libavcodec-dev`, `libavutil-dev`, `libswscale-dev`, and
`libswresample-dev` on Debian/Ubuntu, `ffmpeg-devel` on Fedora, and `ffmpeg` on
Arch Linux. See [System dependencies](#system-dependencies).

## 8. How to detect compiler versions

Run these from any shell; no developer environment is required on Linux:

```bash
g++ --version | head -n 1
clang++ --version | head -n 1
cmake --version | head -n 1
ninja --version
git --version
qmake6 -query QT_VERSION 2>/dev/null || qmake -query QT_VERSION
```

The C++20 check prints the exact compiler and standard library at runtime:

```bash
./build/linux-gcc-debug/bin/keymist_cpp20_check
```

Example output:

```text
Keymist C++20 environment check

  compiler          : GCC 13.2.0
  standard library  : libstdc++ 20230528
  __cplusplus       : 202002
  concepts          : OK
  std::span         : OK
  std::filesystem   : OK
  std::ranges       : OK
  std::jthread      : OK
  std::format       : OK

Required C++20 features verified.
```

## 9. How to select GCC

GCC is the default for the Linux presets. `linux-base` sets
`CMAKE_CXX_COMPILER` to `g++` by name, so the compiler is resolved from `PATH`.

```bash
cmake --preset linux-gcc-debug
```

To select a specific GCC installation manually, use a fresh build directory:

```bash
cmake -S . -B build/linux-gcc-debug \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER=g++-13
```

`g++-13` is still a name, not an absolute path. CMake records the resolved
compiler in the build directory.

## 10. How to select Clang

Use the prepared Clang presets when `clang++` is installed:

```bash
cmake --preset linux-clang-debug
cmake --build --preset linux-clang-debug
ctest --preset linux-clang-debug --output-on-failure
```

Manual equivalent:

```bash
cmake -S . -B build/linux-clang-debug \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER=clang++
```

Rules:

- Use a **separate build directory** for Clang. CMake fixes the compiler when a
  build directory is first configured and cannot switch it later.
- Do not set `-stdlib=libc++` unless you have deliberately built the whole
  dependency stack with libc++. Qt from distribution packages uses libstdc++.
- The Clang presets were **not executed** in the environment that prepared this
  document because Clang was unavailable. They are provided for local
  validation and are marked accordingly.

## 11. How to configure CMake

Check the available presets:

```bash
cmake --list-presets
```

Configure GCC Debug:

```bash
cmake --preset linux-gcc-debug
```

If Qt is not in a standard system prefix, export its location first:

```bash
export CMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/gcc_64"
cmake --preset linux-gcc-debug
```

A successful configure reports:

```text
-- The CXX compiler identification is GNU 13.2.0
-- Keymist compiler: GNU 13.2.0 (C++20)
-- Found Qt 6.8.3 (Core, Gui, Widgets)
```

Use one Qt kit per build directory. If you change `CMAKE_PREFIX_PATH` or the
compiler, delete the build directory and configure again.

The presets use Ninja. To use Unix Makefiles instead, configure a separate
directory manually:

```bash
cmake -S . -B build/linux-gcc-makefiles \
    -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER=g++
cmake --build build/linux-gcc-makefiles -j"$(nproc)"
```

## 12. How to build Debug

```bash
cmake --build --preset linux-gcc-debug
```

Output:

```text
build/linux-gcc-debug/bin/keymist
build/linux-gcc-debug/bin/keymist_cpp20_check
```

Debug uses CMake's standard Linux flags:

- `-g` for debug symbols;
- no optimization (`-O0`);
- `-Wall -Wextra -Wpedantic` from `keymist_compile_options`;
- `-std=c++20` (extensions disabled);
- no `-Werror`.

Run it:

```bash
./build/linux-gcc-debug/bin/keymist
```

## 13. How to build Release

```bash
cmake --build --preset linux-gcc-release
```

Output:

```text
build/linux-gcc-release/bin/keymist
build/linux-gcc-release/bin/keymist_cpp20_check
```

Release uses CMake's standard Linux flags:

- `-O3 -DNDEBUG`;
- `-std=c++20`, `-Wall -Wextra -Wpedantic`;
- no `-march=native`, no link-time optimization, no aggressive flags.

If you need optimized code with symbols, configure a separate
`RelWithDebInfo` build directory manually:

```bash
cmake -S . -B build/linux-relwithdebinfo \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_CXX_COMPILER=g++
cmake --build build/linux-relwithdebinfo
```

## 14. How to run tests

```bash
ctest --preset linux-gcc-debug --output-on-failure
ctest --preset linux-gcc-release --output-on-failure
```

Clang, when available:

```bash
ctest --preset linux-clang-debug --output-on-failure
ctest --preset linux-clang-release --output-on-failure
```

The suite contains `cpp20_check`, which verifies the language mode and
representative C++20 library features. It links `Threads::Threads` so
`std::jthread` works on Linux as well as Windows.

On a headless machine, verify application startup without a display:

```bash
./build/linux-gcc-debug/bin/keymist -platform offscreen
```

## 15. How to clean build directories

Remove build output without touching sources:

```bash
cmake --build --preset linux-gcc-debug --target clean
```

Remove a build directory completely, for example after changing the compiler or
Qt kit:

```bash
rm -rf build/linux-gcc-debug
```

Repeat for `linux-gcc-release`, `linux-clang-debug`, and
`linux-clang-release`. `build/` is ignored by Git; never commit it.

## 16. Common compiler errors

| Error | Cause | Fix |
| --- | --- | --- |
| `g++: command not found` | No C++ compiler installed | Install `build-essential` / `gcc-c++` / `base-devel`. |
| `clang++: command not found` | Clang is not installed | Install the distribution's Clang package, or use GCC. |
| `error: unrecognized command-line option '-std=c++20'` | Compiler is too old | Upgrade to GCC 11+ or Clang 14+. |
| `#error "Keymist requires C++20..."` | The standard was not applied | Reconfigure in a fresh directory; do not override `CMAKE_CXX_STANDARD`. |
| `CMake Error: CMAKE_CXX_COMPILER not set` | Compiler missing or not on `PATH` | Install a compiler or pass `-DCMAKE_CXX_COMPILER=...`. |
| `Could not find a package configuration file provided by "Qt6"` | Qt development files missing | Install `qt6-base-dev` / `qt6-qtbase-devel` / `qt6-base`, or set `CMAKE_PREFIX_PATH`. |
| `Missing components: Core, Gui, Widgets` | Incomplete Qt installation | Install the full Qt base development package. |
| `fatal error: QtWidgets/QMainWindow: No such file or directory` | Qt headers not found | Point `CMAKE_PREFIX_PATH` at the kit root, not at `bin` or `include`. |
| `undefined reference to 'pthread_create'` | Thread library not linked | Link `Threads::Threads`; the C++20 check already does. |
| `undefined reference to std::filesystem::...` | GCC older than 9 | Upgrade GCC; GCC 11+ integrates `<filesystem>`. |
| `moc: command not found` | Qt tools missing | Install the Qt base development/tools package. |
| `Ninja: command not found` | Ninja not installed | Install Ninja or use `-G "Unix Makefiles"`. |
| `CMakeCache.txt directory ... is different` | Build directory moved or reused | Delete the build directory and configure again. |
| `You have changed variables that require your cache to be deleted` | Compiler or Qt kit changed in place | Use a separate build directory; never switch compilers in an existing one. |
| `cannot find -lQt6Widgets` | Qt libraries missing or wrong architecture | Install the correct x86_64 development package. |
| `std::format` reported unavailable | libstdc++ older than GCC 13 | Expected on GCC 11/12; not a build failure. |
| `cc1plus: error: bad value 'native' for '-march='` | Unsupported `-march=native` | Do not add CPU-specific flags to project builds. |

## 17. Qt compatibility problems

| Problem | Detection | Fix |
| --- | --- | --- |
| Qt older than 6.5 | `qmake6 -query QT_VERSION` | Use a newer distribution or the official Qt installer. |
| Qt built with a different GCC ABI | Link errors or startup crashes | Use the distribution Qt with the distribution GCC, or a Qt kit built for the same compiler. |
| Clang with libc++ and Qt from libstdc++ | Link or runtime ABI errors | Use Clang's default libstdc++; do not pass `-stdlib=libc++`. |
| Debug application with release Qt | Link errors for debug Qt libraries | Use a matching Debug Qt build; distribution packages are release-only, so use Debug for Keymist but release Qt is normal on Linux. |
| 32-bit Qt with a 64-bit build | `file` or linker architecture mismatch | Use x86_64 packages and a 64-bit compiler. |
| Two Qt installations | CMake finds the wrong version | Set `CMAKE_PREFIX_PATH` to one kit, delete the cache, reconfigure. |
| Missing `xcb` platform plugin | `qt.qpa.plugin: Could not load the Qt platform plugin "xcb"` | Install runtime XCB packages, for example `libxcb-cursor0` and `libxkbcommon-x11-0`. |
| No display server | `qt.qpa.xcb: could not connect to display` | Run in a desktop session or use `-platform offscreen`. |
| Wayland session | Qt selects Wayland and a plugin is missing | Install the Qt Wayland plugin package, or set `QT_QPA_PLATFORM=xcb` for testing. |

Qt packages from a distribution are normally release builds; that is expected
on Linux. The Debug/Release distinction matters most on Windows, where Qt ships
both debug and release libraries.

## 18. Distribution-specific installation commands

The commands in this section install **system packages**. They are examples for
a developer to run manually. The project does not execute them, and they were
not executed while preparing this guide.

### Ubuntu / Debian

Package installation (manual):

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev git

# Optional compiler and debugger
sudo apt install clang lldb

# Optional runtime libraries for the xcb platform plugin
sudo apt install libxcb-cursor0 libxkbcommon-x11-0
```

Project build (after packages are installed):

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug --output-on-failure
./build/linux-gcc-debug/bin/keymist
```

If the distribution Qt is older than 6.5, install Qt with the official
installer and set `CMAKE_PREFIX_PATH` to its `gcc_64` directory.

### Fedora

Package installation (manual):

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel git

# Optional compiler and debugger
sudo dnf install clang lldb

# Optional runtime libraries for the xcb platform plugin
sudo dnf install xcb-util-cursor libxkbcommon-x11
```

Project build (after packages are installed):

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug --output-on-failure
./build/linux-gcc-debug/bin/keymist
```

### Arch Linux

Package installation (manual):

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base git

# Optional compiler and debugger
sudo pacman -S --needed clang lldb

# Optional runtime libraries for the xcb platform plugin
sudo pacman -S --needed xcb-util-cursor libxkbcommon-x11
```

Project build (after packages are installed):

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug --output-on-failure
./build/linux-gcc-debug/bin/keymist
```

Package names and Qt versions change between releases. Verify with
`apt search qt6-base`, `dnf search qt6-qtbase`, or `pacman -Ss qt6-base` before
installing.

## Architecture and portability

- The primary Linux architecture is **x86_64**. The presets do not pin an
  architecture; the selected compiler target determines it.
- Do not add `-m32` or a 32-bit toolchain. Keep the compiler, Qt, and future
  FFmpeg libraries on the same architecture.
- The application sources use only standard C++20 and Qt. There are no
  compiler-specific headers, `__attribute__` extensions, or Windows-only
  includes.
- `#pragma once` is supported by GCC, Clang, and MSVC.
- `qt_add_executable(... WIN32 ...)` and `WIN32_EXECUTABLE` are harmless on
  Linux; CMake ignores the Windows subsystem property there.
- The C++20 check reports the compiler and standard library through standard
  feature-test macros, with `__GNUC__`/`__clang__` used only for display.
- The only platform-specific CMake is the MSVC runtime selection in the root
  `CMakeLists.txt`, guarded by `if(MSVC)`. GCC and Clang are unaffected.
- No compiler installation path is hardcoded. Compilers are selected by name
  (`g++`, `clang++`) and resolved from `PATH`.

## Debugging and diagnostics

- **Debug** builds use `-g` and no optimization, so `gdb` and `lldb` can step
  through the application and inspect Qt types.
- **Release** builds use `-O3 -DNDEBUG`. Use `RelWithDebInfo` when you need
  optimized code with symbols.
- Debug symbols are separate from optimization; do not add `-s` (strip) to
  development builds.
- Sanitizers are optional and must not be enabled in normal builds. To try
  AddressSanitizer and UndefinedBehaviorSanitizer in a separate directory:

  ```bash
  cmake -S . -B build/linux-asan \
      -G Ninja \
      -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_CXX_COMPILER=g++ \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
  cmake --build build/linux-asan
  ```

  Qt may report leaks at shutdown; use `ASAN_OPTIONS=detect_leaks=0` only when
  investigating a specific issue.
- `compile_commands.json` is generated for Ninja builds (the project sets
  `CMAKE_EXPORT_COMPILE_COMMANDS ON`) and can be used by clangd or
  `clang-tidy`.
- To inspect the real flags, build verbosely:

  ```bash
  cmake --build --preset linux-gcc-debug --verbose
  ```

## System dependencies

| Category | Dependency | Status |
| --- | --- | --- |
| Mandatory | GCC 11+ (`g++`) or Clang 14+ (`clang++`) | Required |
| Mandatory | CMake 3.21+ | Required |
| Mandatory | Ninja or Make | Required |
| Mandatory | Qt 6.5+ Core, Gui, Widgets development files | Required |
| Mandatory | `binutils`, libc development files | Required |
| Mandatory | Git | Required to clone |
| Optional | gdb / lldb | Debugging |
| Optional | ccache | Faster rebuilds |
| Optional | clang-tidy, valgrind | Analysis |
| Optional | libc++ | Only for deliberate experiments; not Qt-compatible |
| Future | FFmpeg development libraries | Not used in 0.1.0 |

FFmpeg is not integrated yet. Do not install or link FFmpeg for this task.
When it is added, discovery belongs in `cmake/Dependencies.cmake` behind an
imported target, exactly like Qt, and the runtime libraries must be deployed
separately.

## Verification checklist

Run these on a Linux machine. They are the commands used by the task
verification and are **not** claimed as executed here.

```bash
# Toolchain
g++ --version
clang++ --version            # only if Clang is installed
cmake --version
ninja --version
qmake6 -query QT_VERSION 2>/dev/null || qmake -query QT_VERSION

# Presets
cmake --list-presets

# GCC Debug
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug --output-on-failure

# GCC Release
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release --output-on-failure

# Clang Debug and Release (only when clang++ is installed)
cmake --preset linux-clang-debug
cmake --build --preset linux-clang-debug
ctest --preset linux-clang-debug --output-on-failure

cmake --preset linux-clang-release
cmake --build --preset linux-clang-release
ctest --preset linux-clang-release --output-on-failure

# Artifacts and linkage
file build/linux-gcc-debug/bin/keymist
ldd build/linux-gcc-debug/bin/keymist | grep -i qt

# Startup (desktop session) and headless smoke test
./build/linux-gcc-debug/bin/keymist
./build/linux-gcc-debug/bin/keymist -platform offscreen
```

Expected results:

- Configure prints `Keymist compiler: GNU ... (C++20)` and
  `Found Qt 6.x (Core, Gui, Widgets)`.
- `file` reports `ELF 64-bit LSB pie executable, x86-64`.
- `ldd` shows the Qt 6 Core, Gui, and Widgets libraries.
- `ctest` reports `100% tests passed out of 1`.
- The application opens a window titled `Keymist` and closes normally, or runs
  with the offscreen platform in a headless session.

See [CMake build system](CMAKE_SETUP.md) for preset details and
[Qt 6 Widgets setup](QT6_SETUP.md) for Qt installation and runtime deployment.
