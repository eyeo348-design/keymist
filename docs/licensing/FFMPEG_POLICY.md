# Keymist FFmpeg Policy

**Status: authoritative FFmpeg integration and licensing policy for Keymist.**

This document establishes Keymist's policy for FFmpeg integration, licensing,
build configuration, and distribution. It is the single source of truth for
FFmpeg-related decisions.

It follows from the evidence in [`docs/development/LICENSE_AUDIT.md`] and
[`docs/development/LICENSING_POLICY.md`], and it is maintained alongside
[`THIRD_PARTY_NOTICES.md`].

**Important license notice:** The Keymist `LICENSE` file at the repository root
currently states that *no license has been selected*. Keymist is therefore not
GPL-3.0-only today. Any FFmpeg integration decision must be re-verified once the
Keymist project license is finalized. This policy is written to be compatible
with both an open-source and a proprietary distribution model, pending that
decision.

## Related documents

| Document | Purpose |
|----------|---------|
| [`docs/development/LICENSE_AUDIT.md`] | Third-party license audit, including FFmpeg licensing analysis |
| [`docs/development/LICENSING_POLICY.md`] | Dependency acceptance and review policy |
| [`docs/development/DEPENDENCY_MANAGEMENT.md`] | How dependencies are declared, pinned, and discovered |
| [`THIRD_PARTY_NOTICES.md`] | Third-party component inventory, license texts, and notices |
| [`docs/media/FFMPEG_INTEGRATION.md`] | Technical integration: native backend architecture, build, tests, deployment review |
| [`docs/architecture/MEDIA_PROBING.md`] | Implemented metadata probing system (external `ffprobe` default, opt-in native backend) |
| [`docs/architecture/OWNERSHIP_AND_THREADING.md`] | Threading and ownership rules, including FFmpeg RAII wrappers |

[`docs/development/LICENSE_AUDIT.md`]: ../development/LICENSE_AUDIT.md
[`docs/development/LICENSING_POLICY.md`]: ../development/LICENSING_POLICY.md
[`docs/development/DEPENDENCY_MANAGEMENT.md`]: ../development/DEPENDENCY_MANAGEMENT.md
[`THIRD_PARTY_NOTICES.md`]: ../../THIRD_PARTY_NOTICES.md
[`docs/media/FFMPEG_INTEGRATION.md`]: ../media/FFMPEG_INTEGRATION.md
[`docs/architecture/MEDIA_PROBING.md`]: ../architecture/MEDIA_PROBING.md
[`docs/architecture/OWNERSHIP_AND_THREADING.md`]: ../architecture/OWNERSHIP_AND_THREADING.md

## 1. Current FFmpeg integration status

> **Technical integration exists; redistribution is still blocked.** An opt-in
> native metadata-probing backend can link FFmpeg when Keymist is configured
> with `KEYMIST_ENABLE_FFMPEG=ON`. The default build and default application
> backend are unchanged. Implementing the technical integration does not
> approve FFmpeg for official redistribution, does not resolve the Keymist
> license, and does not satisfy LGPL/GPL compliance by itself. See
> [`docs/media/FFMPEG_INTEGRATION.md`] for the technical contract and section 8
> below for the policy gate.

| Question | Answer |
|----------|--------|
| Is any FFmpeg library linked? | **Not in default builds.** `KEYMIST_ENABLE_FFMPEG=OFF` links no FFmpeg library. An explicit `KEYMIST_ENABLE_FFMPEG=ON` build links `libavformat`, `libavcodec`, and `libavutil` for native metadata probing only. |
| Is FFmpeg bundled or vendored? | **No.** No FFmpeg source, headers, libraries, or binaries are in the repository or build output. |
| Is `ffprobe` used? | **Yes**, as an optional external child process for metadata probing, and it remains the default probe backend. |
| Is `ffprobe` bundled? | **No.** It is resolved through `PATH` at runtime. |
| Is FFmpeg a CMake dependency? | **Optional, off by default.** `KEYMIST_ENABLE_FFMPEG=ON` discovers headers/libraries through `cmake/FindFFmpeg.cmake` and `cmake/Dependencies.cmake`. |
| Is FFmpeg in CI? | **Yes, for technical validation only.** A dedicated Linux GCC job installs pinned Ubuntu 24.04 FFmpeg 6.1.1 development packages and runs the FFmpeg-enabled tests. The regular Windows/Linux matrix remains FFmpeg-disabled by default. |

### 1.1 What exists today

The metadata probing system in `src/media/probe/` supports two backends behind
the same `ProbeBackend` interface:

- **Default:** `FfprobeBackend` runs an optional external `ffprobe` executable
  as a child process and parses its JSON output. A missing executable is a
  structured `BackendUnavailable` / `BackendInitializationFailed` failure, not
  a startup failure. `Application.cpp` still selects this backend.
- **Opt-in:** `FfmpegBackend` links `libavformat`, `libavcodec`, and `libavutil`
  when `KEYMIST_ENABLE_FFMPEG=ON` and reads container/stream metadata in-process
  through `avformat_open_input()` and `avformat_find_stream_info()` only. It
  does not decode frames or samples. `FfmpegRuntime` exposes Keymist-owned
  runtime/version/error information without leaking FFmpeg types. Native and
  JSON results share the same normalization and validation rules.
- `keymist_media` has no FFmpeg dependency when the option is `OFF`. The
  integration is Qt-independent and can be built with `KEYMIST_BUILD_APP=OFF`.
- Local development verification used a development-only FFmpeg 9.1 shared
  build on Windows; it is not committed, downloaded by CMake, or an approved
  release dependency.

### 1.2 What does not exist

No FFmpeg decoding, encoding, filtering, transcoding, hardware acceleration,
preview, playback, audio output, or render pipeline exists. These are future
work and require their own licensing and architecture review.

## 2. FFmpeg's own license

Verified from <https://ffmpeg.org/legal.html> and FFmpeg's `LICENSE.md`:

| Component | License | Notes |
|-----------|---------|-------|
| Most FFmpeg source files | **LGPL v2.1 or later** | Base library code |
| Some files | MIT / BSD-style | Permissive subsets |
| FFmpeg in combination | **LGPL v2.1+** | Combined library license |
| Optional parts with `--enable-gpl` | **GPL v2 or later** | Activated only by the flag |
| With `--enable-version3` | (L)GPL version 3 | Upgrades version |
| With `--enable-nonfree` | **Unredistributable** | Incompatible components allowed |

Three build classes:

| Build | Configure flags | Resulting license | Redistributable with open-source Keymist |
|-------|----------------|-------------------|------------------------------------------|
| LGPL build | default (no `--enable-gpl`, no `--enable-nonfree`) | LGPL v2.1+ | **Yes**, with LGPL compliance |
| GPL build | `--enable-gpl` | GPL v2+ | **Only if Keymist is GPL** |
| Nonfree build | `--enable-nonfree` | Unredistributable | **No** |

## 3. Approved and prohibited configure flags

### 3.1 Prohibited in any distributed build

| Flag | Reason |
|------|--------|
| `--enable-nonfree` | Makes the binary **unredistributable**. Prohibited per [`LICENSING_POLICY.md`] section 5. |
| `--enable-gpl` | Makes FFmpeg GPL v2+. Linking it into Keymist makes the combined work GPL, which conflicts with a proprietary distribution and must be separately approved if Keymist chooses GPL. |

### 3.2 Approved (default profile)

| Flag | Setting | Reason |
|------|---------|--------|
| `--enable-gpl` | **Disabled** (default) | Keeps FFmpeg under LGPL |
| `--enable-nonfree` | **Disabled** (default) | Keeps the binary redistributable |
| `--enable-version3` | **Decided deliberately** | Required for some external libraries (gmp, libaribb24, liblensfun, mbedTLS); ships LGPLv3/GPLv3 texts if used |
| Linking | **Shared libraries** | Keeps Keymist a "work that uses the library" under LGPL, matching the Qt model |

### 3.3 Explicitly disallowed external libraries

Do not enable GPL external codec libraries, which require `--enable-gpl`:

- `libx264` (GPLv2)
- `libx265` (GPLv2)
- `libxvid` (GPLv2)
- `fdk-aac` (incompatible with GPL, requires `--enable-nonfree`)
- `openssl` (incompatible with GPL, requires `--enable-nonfree`)

Permissive external libraries (MIT, BSD, zlib, libpng, etc.) may be enabled
after individual license verification, per [`LICENSING_POLICY.md`] section 5.

## 4. Approved build profiles

Keymist defines a small, explicit set of build profiles. No other FFmpeg
configuration is approved for distribution without a separate policy update.

### Profile A — Official Redistributable Build (default)

This is the primary profile for official Keymist releases.

| Requirement | Status |
|-------------|--------|
| Fully compatible with Keymist's open-source direction | ✅ |
| No `--enable-nonfree` | ✅ |
| No `--enable-gpl` | ✅ |
| No incompatible external dependencies | ✅ |
| Explicitly controlled component selection | ✅ |
| Reproducible and documented configuration | ✅ |
| Supports Windows and Linux | ✅ |
| Supports media import, decoding, encoding, filtering, audio workflows | ✅ (planned) |

**Configure arguments (require verification against the actual FFmpeg version):**

```text
--disable-gpl
--disable-nonfree
--enable-shared
--disable-static
```

**Note:** These arguments are recommended by the existing policy documents but
have **not** been verified against a Profile A FFmpeg build. The local
development FFmpeg 9.1 build used for technical verification is GPL-enabled and
the CI Ubuntu FFmpeg 6.1.1 packages have not been audited for Profile A; neither
is an approved release configuration. They must be validated before any release.

### Profile B — Extended GPL-Compatible Build

Not approved. No extended GPL-compatible profile provides a meaningful benefit
over Profile A at this time. If a future requirement justifies GPL-enabled FFmpeg
components, a separate licensing decision is required first.

### Profile C — Developer / Minimal Build

Not separately configured. Developer builds use Profile A with debugging
instrumentation (AddressSanitizer / UndefinedBehaviorSanitizer) as described in
[`docs/development/CompilerOptions.cmake`]. A developer may point an opt-in
FFmpeg-enabled Keymist build (`KEYMIST_ENABLE_FFMPEG=ON`) at any locally
installed FFmpeg for technical work; such a build is development-only and does
not approve that FFmpeg binary for distribution.

## 5. Component selection policy

FFmpeg components are classified as follows:

| Classification | Components | Status |
|----------------|------------|--------|
| Required for current implementation | Opt-in `libavformat`, `libavcodec`, `libavutil` for the native metadata probe backend; external `ffprobe` is the default and links nothing | Implemented with `KEYMIST_ENABLE_FFMPEG=ON`; disabled by default |
| Approved for future implementation | `libavformat`, `libavcodec`, `libavutil`, `libswscale`, `libswresample`, `libavfilter` | Profile A, subject to license verification |
| Optional and justified | `libavdevice` (only if required), `libpostproc` (only if justified and legally approved) | Requires separate review |
| Excluded due to licensing | `libx264`, `libx265`, `libxvid`, `fdk-aac`, `openssl` | Require `--enable-gpl` or `--enable-nonfree` |
| Excluded because unnecessary | All demuxers/muxers/decoders/encoders not needed by Keymist workflows | Not enabled |
| Requires further investigation | Hardware acceleration backends, color management, HDR | See section 7 |

**Rule:** Enable only components required by an implemented Keymist feature. Do
not enable components speculatively.

## 6. Functional coverage mapping

The following table maps Keymist workflows to FFmpeg capability status:

| Workflow | FFmpeg capable? | Implemented in Keymist? | Status |
|----------|----------------|------------------------|--------|
| Media import and probing | Yes (external `ffprobe` default; optional in-process metadata probe with linked FFmpeg libraries) | Yes (metadata only) | Implemented |
| Video decoding | Yes (Profile A) | No | Future work |
| Video encoding | Yes (Profile A) | No | Future work |
| Pixel format conversion | Yes (Profile A) | No | Future work |
| Scaling and resizing | Yes (Profile A) | No | Future work |
| Frame-rate conversion | Yes (Profile A) | No | Future work |
| Audio decoding/encoding | Yes (Profile A) | No | Future work |
| Audio resampling | Yes (Profile A) | No | Future work |
| Reliable seeking | Yes (Profile A) | No | Future work |
| Export profiles | Yes (Profile A) | No | Future work |
| Color processing/grading | Partial (Profile A) | No | Future work |
| Keyframe-driven filter changes | Partial (Profile A) | No | Future work |
| Compositing | Partial (Profile A) | No | Future work |
| Proxy generation | Yes (Profile A) | No | Future work |
| Thumbnail generation | Yes (Profile A) | No | Future work |
| Hardware-accelerated decode | Partial (vendor-specific) | No | Future work, see section 7 |

**Rule:** FFmpeg capability does not equal application functionality. Every
workflow marked "Future work" requires separate architectural design and
implementation before it is available to users.

## 7. Hardware acceleration policy

Software decoding and encoding must remain a supported fallback. No hardware
backend is required for a working Keymist installation.

| Backend | Platform | Build requirements | Runtime requirements | Licensing | Redistribution | Status |
|---------|----------|-------------------|---------------------|-----------|----------------|--------|
| NVDEC/NVENC | Windows/Linux | NVIDIA CUDA SDK | NVIDIA GPU + driver | Proprietary SDK terms | Not redistributable by Keymist | Excluded |
| Quick Sync | Windows/Linux | Intel Media SDK | Intel GPU + driver | Proprietary SDK terms | Not redistributable by Keymist | Excluded |
| VAAPI | Linux | libva | VAAPI driver | Varies by driver | Varies | Excluded |
| Vulkan | Windows/Linux | Vulkan SDK | Vulkan-capable GPU | Apache-style | Not redistributable by Keymist | Excluded |

**Rule:** Do not enable a hardware backend solely because FFmpeg exposes a
configure flag. Prioritize compatibility with ordinary and older hardware.

## 8. Linking and redistribution model

| Aspect | Policy |
|--------|--------|
| Linking | **Shared libraries only** for distributed builds. Dynamic linking keeps Keymist a "work that uses the library" under LGPL, matching the Qt model. |
| Static linking | **Prohibited** for distributed FFmpeg builds unless a separate licensing decision is made (static linking of LGPL generally requires providing Keymist's own source under LGPL). |
| Bundling | FFmpeg DLLs/shared libraries may be bundled with the Keymist installer only after a complete notice set is assembled. |
| Source distribution | The exact FFmpeg source corresponding to distributed binaries must be available, with a `git diff` of any changes and the configure line documented. |

## 9. Third-party notices and compliance

When FFmpeg is linked or bundled, the following must be included in the
distribution:

- FFmpeg's `LICENSE.md` and `COPYING.GPLv2` / `COPYING.GPLv3` (as applicable)
- The license text and copyright notice for every enabled external library
- The exact FFmpeg version, source revision, and configure line
- A `git diff` of any patches or modifications to FFmpeg
- FFmpeg attribution text in the about box and on download pages
- Mention of FFmpeg in the EULA (if applicable)

Codec patent obligations (H.264, HEVC, MPEG-4, etc.) are separate from copyright
licensing and require separate, jurisdiction-specific legal review before
commercial distribution of codec functionality.

## 10. Automated compliance validation (recommended)

The build system can support lightweight checks without a large framework:

- **Version verification:** Capture and record the FFmpeg version at configure time.
- **Configure argument capture:** Record the exact configure arguments used.
- **Forbidden flag detection:** Detect `--enable-nonfree` and `--enable-gpl` in FFmpeg builds and fail configuration for official redistributable builds.
- **Dependency inspection:** Inspect enabled external libraries and compare against the approved list.
- **Build manifest:** Generate a machine-readable manifest containing FFmpeg version, source revision, build profile, configure arguments, enabled libraries, external dependency versions, license identifiers, build platform, and build metadata.

Automated checks cannot fully determine legal compatibility. Where a check
requires manual review, that limitation must be explicitly reported.

## 11. Windows distribution requirements

| Item | Requirement |
|------|-------------|
| FFmpeg DLLs | Only shared-library builds; DLLs discovered alongside the executable or through a documented deployment path |
| Runtime libraries | Match the MSVC dynamic CRT (`/MD` Release, `/MDd` Debug) to maintain ABI compatibility |
| Version consistency | All FFmpeg DLLs from the same build; no mixing of versions |
| Third-party notices | FFmpeg license texts and external library notices shipped with the installer/archive |
| `D3Dcompiler_47.dll` | May be copied by `windeployqt` on Windows; governed by Microsoft Windows SDK / DirectX terms, reviewed with Qt notices |

## 12. Linux distribution requirements

| Item | Requirement |
|------|-------------|
| Shared libraries | `.so` files from the same FFmpeg build; runtime discovery through `LD_LIBRARY_PATH` or `rpath` |
| System FFmpeg vs bundled | System FFmpeg acceptable if version and configure line meet Profile A; bundled FFmpeg preferred for reproducibility |
| ABI compatibility | Verify against the exact FFmpeg version; no mixing of distribution packages with Keymist-built libraries |
| Packaging declarations | Declare FFmpeg as a runtime dependency with the exact version and license |
| `pkg-config` | Preferred discovery mechanism for FFmpeg libraries and headers |

## 13. Configuration management

FFmpeg version and configuration are declared in one place:

- `cmake/Dependencies.cmake` — minimum version pin and opt-in (`KEYMIST_ENABLE_FFMPEG`, default `OFF`) discovery integration
- `cmake/FindFFmpeg.cmake` — header/library/DLL discovery and ABI validation for `avformat`, `avcodec`, `avutil`
- `docs/licensing/FFMPEG_CONFIGURATION.md` — exact configure arguments per profile
- `docs/media/FFMPEG_INTEGRATION.md` — technical integration contract and platform notes

To update the FFmpeg version:

1. Change the value in `cmake/Dependencies.cmake`.
2. Update `docs/licensing/FFMPEG_CONFIGURATION.md`.
3. Re-verify the license from FFmpeg's own `LICENSE.md` for the new version.
4. Re-check all enabled external libraries and their licenses.
5. Update `THIRD_PARTY_NOTICES.md` and add any new license texts to `licenses/third_party/`.
6. Rebuild and run the tests.

## 14. Policy update procedure

This policy is updated when:

- FFmpeg is integrated as a linked dependency.
- The FFmpeg version changes (licensing can change between versions).
- A new external library is enabled.
- The linking model changes (shared to static, or vice versa).
- The Keymist project license is finalized.
- A distribution model is added (installer, archive, package manager).

Any change requires:

1. License verification from FFmpeg's own license files for the exact version.
2. External library license review.
3. Maintainer approval.
4. Updates to `THIRD_PARTY_NOTICES.md` and `licenses/third_party/` in the same change.
5. Updates to this document and `FFMPEG_CONFIGURATION.md`.

## 15. Open items and legal review

| Item | Status | Required action |
|------|--------|-----------------|
| Keymist project license | **Unresolved** | `LICENSE` says no license selected; finalize before distribution |
| FFmpeg version selection | **Unresolved for distribution** | Technical verification used FFmpeg 9.1 (local Windows dev build, GPL-enabled) and 6.1.1 (CI Ubuntu packages); no FFmpeg build is approved as the official distribution dependency |
| FFmpeg configure line verification | **Unverified for Profile A** | Configure arguments not tested against a verified Profile A source build; neither verified binary matches Profile A yet |
| External library license audit | **Incomplete** | Per-library verification required before enabling any |
| Codec patent review | **Not performed** | Jurisdiction-specific legal review required for H.264, HEVC, MPEG, AAC, MP3, etc. |
| Complete Qt third-party notice set | **Incomplete** | Related but separate; see `THIRD_PARTY_NOTICES.md` section E |
| Hardware acceleration decision | **Deferred** | All backends excluded pending separate review |

All items marked "Unverified" or "Not performed" require qualified legal review
before any binary distribution that includes FFmpeg.
