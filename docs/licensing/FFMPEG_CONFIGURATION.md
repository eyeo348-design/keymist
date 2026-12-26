# Keymist FFmpeg Configuration

**Status: recommended configuration arguments, pending verification against a real FFmpeg installation.**

This document records the exact FFmpeg configure arguments for each approved
build profile, required libraries and components, explicitly disabled
components, platform differences, build prerequisites, reproducibility
instructions, expected build outputs, and validation procedures.

**Important:** These configure arguments have **not** been verified against a
locally installed FFmpeg in this environment. No FFmpeg binary, headers, or
SDK is available for testing. They are derived from the policy in
[FFMPEG_POLICY.md](FFMPEG_POLICY.md) and the existing licensing analysis in
[`docs/development/LICENSE_AUDIT.md`] and
[`docs/development/LICENSING_POLICY.md`]. They must be validated before any
release.

## Related documents

| Document | Purpose |
|----------|---------|
| [FFMPEG_POLICY.md](FFMPEG_POLICY.md) | Authoritative FFmpeg integration and licensing policy |
| [`docs/development/LICENSE_AUDIT.md`] | FFmpeg licensing analysis |
| [`docs/development/LICENSING_POLICY.md`] | Dependency acceptance policy |
| [`docs/development/DEPENDENCY_MANAGEMENT.md`] | Dependency declaration strategy |

[`docs/development/LICENSE_AUDIT.md`]: ../development/LICENSE_AUDIT.md
[`docs/development/LICENSING_POLICY.md`]: ../development/LICENSING_POLICY.md
[`docs/development/DEPENDENCY_MANAGEMENT.md`]: ../development/DEPENDENCY_MANAGEMENT.md

## 1. Approved build profiles

| Profile | Purpose | Default for release? |
|---------|---------|----------------------|
| **Profile A** — Official Redistributable | Official Keymist releases | ✅ Yes |
| **Profile B** — Extended GPL-Compatible | Not approved | ❌ No |
| **Profile C** — Developer / Minimal | Not separately configured; uses Profile A with sanitizers | ❌ No |

## 2. Profile A — Official Redistributable Build

### 2.1 Approved configure arguments

```text
--disable-gpl
--disable-nonfree
--enable-shared
--disable-static
```

**Configuration notes:**

| Argument | Reason | Verification status |
|----------|--------|---------------------|
| `--disable-gpl` | Keeps FFmpeg under LGPL v2.1+; prevents GPL v2+ components | Not verified against real FFmpeg |
| `--disable-nonfree` | Keeps the binary redistributable; prohibits unredistributable components | Not verified against real FFmpeg |
| `--enable-shared` | Produces shared libraries; keeps Keymist a "work that uses the library" under LGPL | Not verified against real FFmpeg |
| `--disable-static` | Prevents static linking, which would require providing Keymist's own source under LGPL | Not verified against real FFmpeg |

### 2.2 Explicitly disabled components

The following components must **not** be enabled in Profile A:

| Component | Reason |
|-----------|--------|
| `libx264` | GPLv2; requires `--enable-gpl` |
| `libx265` | GPLv2; requires `--enable-gpl` |
| `libxvid` | GPLv2; requires `--enable-gpl` |
| `fdk-aac` | Incompatible with GPL; requires `--enable-nonfree` |
| `openssl` | Incompatible with GPL; requires `--enable-nonfree` |
| `--enable-gpl` | Makes FFmpeg GPL v2+; conflicts with proprietary distribution |
| `--enable-nonfree` | Makes the binary unredistributable |

### 2.3 Components requiring deliberate `--enable-version3` decision

The following external libraries require `--enable-version3` if enabled:

| Library | License | Requires `--enable-gpl`? | Requires `--enable-version3`? |
|---------|---------|--------------------------|-------------------------------|
| gmp | LGPLv3 | No | Yes |
| libaribb24 | LGPLv3 | No | Yes |
| liblensfun | LGPLv3 | No | Yes |
| mbedTLS | Apache-2.0 | No | Yes |

**Rule:** Do not enable these libraries unless a Keymist feature requires them.
If enabled, `--enable-version3` must be passed and the LGPLv3/GPLv3 license
texts must be shipped.

### 2.4 Build prerequisites

| Prerequisite | Windows | Linux |
|--------------|---------|-------|
| FFmpeg source or prebuilt binaries | Download from <https://ffmpeg.org/download.html> or build from source | Distribution package or build from source |
| C compiler | MSVC 19.30+ (Visual Studio 2022) | GCC 11+ or Clang 14+ |
| Build system | Make (MSYS2/MinGW) or Visual Studio | Make or Ninja |
| NASM | Required for x86/x86-64 assembly optimizations | Required for x86/x86-64 assembly optimizations |
| `pkg-config` | Optional | Recommended for library discovery |

### 2.5 Build commands (require verification)

**From FFmpeg source:**

```bash
# Configure
./configure --disable-gpl --disable-nonfree --enable-shared --disable-static

# Build
make -j$(nproc)

# Install (to a staging directory, not system paths by default)
make install DESTDIR=/path/to/staging
```

**From prebuilt binaries:**

No configure step is required. Verify that the prebuilt binaries were built
with `--disable-gpl --disable-nonfree --enable-shared --disable-static` or
equivalent, and record the exact build configuration.

### 2.6 Expected build outputs

| Output | Description |
|--------|-------------|
| `avcodec.dll` / `avcodec.so` / `avcodec.lib` / `libavcodec.a` | Encoding/decoding library |
| `avformat.dll` / `avformat.so` / `avformat.lib` / `libavformat.a` | Container/muxing/demuxing library |
| `avutil.dll` / `avutil.so` / `avutil.lib` / `libavutil.a` | Utility library |
| `swscale.dll` / `swscale.so` / `swscale.lib` / `libswscale.a` | Pixel format conversion/scaling |
| `swresample.dll` / `swresample.so` / `swresample.lib` / `libswresample.a` | Audio resampling |
| `avfilter.dll` / `avfilter.so` / `avfilter.lib` / `libavfilter.a` | Filter graph library |
| `ffprobe.exe` / `ffprobe` | Metadata probing tool (external, optional) |

### 2.7 Validation procedures

| Check | Method | Pass criterion |
|-------|--------|----------------|
| Version verification | `ffmpeg -version` or `pkg-config --modversion libavformat` | Matches the declared FFmpeg version |
| Configure argument capture | Inspect `ffbuild/config.log` or `config.asm` | Contains `--disable-gpl --disable-nonfree --enable-shared --disable-static` |
| Forbidden flag detection | `grep -n "enable-nonfree\|enable-gpl" config.log` | No matches for forbidden flags in official builds |
| Library discovery | `find_package` or `pkg-config` for `libavformat`, `libavcodec`, etc. | All required libraries found |
| Header availability | Check `libavformat/avformat.h`, `libavcodec/avcodec.h`, etc. | All required headers present |
| Shared library linkage | `ldd` (Linux) or `dumpbin /dependents` (Windows) | FFmpeg DLLs/shared libraries are dependencies |

## 3. Profile B — Extended GPL-Compatible Build

**Not approved.** No configure arguments are provided because this profile does
not exist. If a future requirement justifies GPL-enabled FFmpeg components:

1. A separate licensing decision is required first.
2. `--enable-gpl` would be passed, making FFmpeg GPL v2+.
3. GPL external libraries (libx264, libx265, libxvid) could be enabled.
4. Keymist's own license would need to be GPL-compatible.
5. This profile would require its own documentation and legal review.

## 4. Profile C — Developer / Minimal Build

**Not separately configured.** Developer builds use Profile A configuration
arguments with debugging instrumentation:

```text
--disable-gpl --disable-nonfree --enable-shared --disable-static
```

Plus compiler flags:
- `-fsanitize=address` (AddressSanitizer, GCC/Clang only)
- `-fsanitize=undefined` (UndefinedBehaviorSanitizer, GCC/Clang only)
- `-fno-omit-frame-pointer`

Sanitizers are development tools and are not applied to Release builds.

## 5. Platform differences

| Aspect | Windows | Linux |
|--------|---------|-------|
| Compiler | MSVC (native FFmpeg build requires MinGW/MSYS2) | GCC or Clang |
| Shared library extension | `.dll` + `.lib` import library | `.so` |
| Library discovery | `CMAKE_PREFIX_PATH`, direct path | `pkg-config`, `LD_LIBRARY_PATH`, `rpath` |
| Runtime discovery | DLL alongside executable or `PATH` | `LD_LIBRARY_PATH` or `rpath` |
| NASM requirement | Required for x86 assembly | Required for x86 assembly |
| Prebuilt availability | Official Windows builds from ffmpeg.org | Distribution packages or ffmpeg.org builds |

**Note:** FFmpeg's official Windows builds use MinGW, not MSVC. Linking MSVC-built
Keymist against MinGW-built FFmpeg may cause ABI incompatibilities (exception
handling, name mangling, CRT differences). Either build FFmpeg with the same
toolchain as Keymist, or use a prebuilt MSVC-compatible FFmpeg distribution and
verify linkage.

## 6. Reproducibility instructions

To reproduce a Profile A build:

1. Record the exact FFmpeg version and source revision (git commit or release tag).
2. Record the exact configure arguments.
3. Record the build platform, compiler version, and build date.
4. Build from source with the same dependencies (NASM version, etc.).
5. Generate a build manifest containing:
   - FFmpeg version and source revision
   - Build profile (Profile A)
   - Configure arguments
   - Enabled libraries and components
   - External dependency versions
   - License identifiers
   - Build platform
   - Build metadata

Store the manifest with the release artifacts and in `THIRD_PARTY_NOTICES.md`.

## 7. Verification status

| Item | Status | Notes |
|------|--------|-------|
| Configure arguments verified | ❌ Not verified | No FFmpeg installed locally |
| Build commands tested | ❌ Not tested | No FFmpeg build environment |
| Library linkage verified | ❌ Not verified | No FFmpeg linked into Keymist |
| Windows DLL discovery | ❌ Not verified | No Windows FFmpeg deployment tested |
| Linux rpath/LD_LIBRARY_PATH | ❌ Not verified | No Linux FFmpeg deployment tested |

All configuration arguments in this document require verification against an
actual FFmpeg installation before any release.

## 8. Open items

| Item | Required action |
|------|-----------------|
| Install FFmpeg locally for verification | Download or build FFmpeg and test the configure arguments |
| Verify `--disable-gpl --disable-nonfree --enable-shared --disable-static` | Run `./configure` and inspect `config.log` |
| Test shared library linkage on Windows | Build a minimal Keymist against FFmpeg DLLs |
| Test shared library linkage on Linux | Build a minimal Keymist against FFmpeg `.so` files |
| Record external library versions and licenses | Inspect `ffbuild/config.log` and FFmpeg `LICENSE.md` |
| Generate FFmpeg build manifest | Create manifest template for releases |
