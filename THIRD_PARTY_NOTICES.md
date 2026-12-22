# Third-party notices

Keymist is built with, and depends on, third-party software. This document
identifies the third-party components that Keymist currently uses, states their
licenses, and records the attribution and redistribution obligations that apply
to them.

- **Applies to:** Keymist 0.1.0 (pre-alpha), source repository.
- **Last reviewed:** 2026-12-01.
- **Maintained alongside:** [`docs/development/DEPENDENCY_MANAGEMENT.md`](docs/development/DEPENDENCY_MANAGEMENT.md).
- **Licensing analysis:** [`docs/development/LICENSE_AUDIT.md`](docs/development/LICENSE_AUDIT.md)
  and [`docs/development/LICENSING_POLICY.md`](docs/development/LICENSING_POLICY.md).

## A. Introduction

Keymist incorporates or depends on software written by third parties. Copyright
in each third-party component remains with its respective owners. Each component
remains governed by its own license, and nothing in Keymist's own license changes
those terms.

This document:

- identifies the known third-party components used by Keymist;
- records each component's license and the obligations that apply to it;
- distinguishes components that are distributed from those used only to build,
  test, or develop Keymist;
- points to the license texts that are required to be included.

This document is **not** a substitute for the original license texts, and it is
not legal advice. Where the original license and this summary disagree, the
original license controls. Components whose redistribution implications are
unclear are flagged for additional legal review rather than assumed acceptable.

## B. Third-party component inventory

Summary:

| Component | Version | License (SPDX) | Category | Distributed with Keymist |
| --- | --- | --- | --- | --- |
| Qt 6 (Core, Gui, Widgets) | 6.8.3 inspected; minimum supported 6.5 | `LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only` | Build and runtime (dynamically linked) | No (not bundled by the build) |
| GoogleTest | 1.14.0 | `BSD-3-Clause` | Test only | No |
| Threads | Platform runtime | Not a separately licensed component | Build and runtime | No (platform runtime) |

The project-file JSON reader and writer in `src/project_io/` are original Keymist
code and add no third-party serialization or JSON dependency. No media decoder,
archive library, compression library, or database is linked.

The remainder of this section gives the full entry for each component.

### B.1 Qt 6 — Core, Gui, Widgets

| Field | Value |
| --- | --- |
| Component | Qt 6 (Qt Base modules: Core, Gui, Widgets) |
| Version | 6.8.3 inspected; the project requires 6.5 or newer and recommends the 6.8 LTS line |
| Copyright holder | The Qt Company Ltd. and other contributors. Individual files carry their own copyright lines; see the Qt sources. Exact years are not reproduced here. |
| License | Qt is dual/triple licensed: commercial, or open source under LGPLv3, or GPLv2/GPLv3. |
| SPDX identifier | `LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only` — verified from the `SPDX-License-Identifier` header of `src/corelib/global/qglobal.h` in `qt/qtbase` tag `v6.8.3`. |
| Official source | <https://code.qt.io/> and <https://www.qt.io/download> |
| Purpose in Keymist | Application object and event loop (`Qt6::Core`), window system and graphics integration (`Qt6::Gui`), and the widget toolkit (`Qt6::Widgets`). Build tools `moc`, `uic`, and `rcc` are used at build time. |
| Dependency category | Build-time and runtime. Dynamically linked. |
| Integration method | `find_package(Qt6 ... COMPONENTS Core Gui Widgets)`; linked through the imported target `Qt6::Widgets`. Qt is never downloaded or rebuilt by the build. |
| Distributed with Keymist | **No.** The only install rule is `install(TARGETS keymist RUNTIME ...)`, which installs the Keymist executable. Qt libraries are not copied into the repository or next to the executable by the build. A deployable folder produced manually with `windeployqt` would include Qt libraries and plugins; packaging and distribution are out of scope for 0.1.0. |
| License text included | Yes: [`licenses/third_party/LGPL-3.0-only.txt`](licenses/third_party/LGPL-3.0-only.txt) and [`licenses/third_party/GPL-3.0-only.txt`](licenses/third_party/GPL-3.0-only.txt). |
| Additional requirements | See the LGPLv3 obligations in section C. **Flagged for additional legal review before any binary distribution.** |

Keymist relies on the LGPLv3 option, not the commercial option and not the GPL
options. Only Qt Base modules are used. GPL-only Qt add-on modules (for example
Qt Charts or Qt Virtual Keyboard) are not used, which keeps the LGPLv3 path
available.

### B.2 GoogleTest

| Field | Value |
| --- | --- |
| Component | GoogleTest (googletest) |
| Version | 1.14.0 (immutable release tag `v1.14.0`) |
| Copyright holder | Copyright 2008, Google Inc. |
| Copyright notice | Reproduced in full in the license text below. |
| License | BSD 3-Clause "New" or "Revised" License |
| SPDX identifier | `BSD-3-Clause` — verified from the `LICENSE` file of the `v1.14.0` sources. |
| Official source | <https://github.com/google/googletest> |
| Purpose in Keymist | Unit-test framework for the core, error-handling, and lifecycle test suites. |
| Dependency category | Test only. Build-time. Not linked into the application. |
| Integration method | `find_package(GTest 1.14)` when installed, otherwise a pinned `FetchContent` checkout of `v1.14.0`. Resolved only when `KEYMIST_BUILD_TESTS=ON`. |
| Distributed with Keymist | **No.** It is not linked into any shipped target and is not part of an application distribution. |
| License text included | Yes: [`licenses/third_party/GoogleTest-BSD-3-Clause.txt`](licenses/third_party/GoogleTest-BSD-3-Clause.txt). |
| Additional requirements | None for an application distribution (the component is not distributed). If GoogleTest binaries were ever redistributed, the BSD-3-Clause notice and disclaimer would have to be reproduced. |

### B.3 Threads (platform thread library)

| Field | Value |
| --- | --- |
| Component | Platform threading support (`Threads::Threads`) |
| Version | Supplied by the platform |
| Copyright holder | The platform/compiler runtime (for example the MSVC C runtime or the GNU C Library). |
| License | Not a separately licensed third-party component. It is part of the operating system or the compiler runtime. |
| SPDX identifier | Not applicable. |
| Official source | The platform toolchain. |
| Purpose in Keymist | `std::thread` and `std::jthread` support for the logging system and tests. |
| Dependency category | Build-time and runtime (platform runtime). |
| Integration method | `find_package(Threads REQUIRED)`; linked through the imported target `Threads::Threads`. On Windows the target is empty; on Linux it adds `-pthread`. |
| Distributed with Keymist | No. It is part of the platform runtime, not a Keymist-bundled library. |
| License text included | Not applicable. |

### B.4 External tools and planned dependencies (not integrated)

The following components are **not** linked, vendored, downloaded, or
distributed by Keymist. They are listed so the boundary is visible, and they must
not be treated as integrated dependencies.

| Component | Status | Role | License |
| --- | --- | --- | --- |
| FFmpeg / ffprobe executable | **Optional external tool, not integrated** | Metadata probing in `src/media` runs `ffprobe` as a child process when the user or a package provides it. No FFmpeg library is linked. | Depends on the exact build: LGPL v2.1+ by default, GPL v2+ with `--enable-gpl`, unredistributable with `--enable-nonfree`. |
| FFmpeg libraries | **Not integrated** | Future decoding/encoding, if ever added | Same as above; a linking decision requires a separate review. |

Keymist's probe adapter compiles without FFmpeg and without the executable. If
`ffprobe` is absent, probing reports a structured backend-unavailable failure and
the rest of the application continues normally. Keymist does not bundle, modify,
or redistribute the tool in this task, so no FFmpeg notice is shipped with the
Keymist binary. Anyone who later bundles a tool binary must review that binary's
exact license and configure line and satisfy the corresponding obligations.

The policy for a future FFmpeg integration (LGPL-compatible build, no
`--enable-gpl`, no `--enable-nonfree`, shared libraries, source distribution) is
documented in [`docs/development/LICENSE_AUDIT.md`](docs/development/LICENSE_AUDIT.md)
and [`docs/development/LICENSING_POLICY.md`](docs/development/LICENSING_POLICY.md).
This entry will be replaced with a full inventory entry only after an FFmpeg
component is actually integrated and its version and configure line are fixed.

## C. License texts and notices

The license texts required for the components above are stored in
[`licenses/third_party/`](licenses/third_party/):

| File | Applies to | Notes |
| --- | --- | --- |
| [`LGPL-3.0-only.txt`](licenses/third_party/LGPL-3.0-only.txt) | Qt 6 | GNU Lesser General Public License v3. The text is the copy shipped by `qt/qtbase` tag `v6.8.3` under `LICENSES/`. |
| [`GPL-3.0-only.txt`](licenses/third_party/GPL-3.0-only.txt) | Qt 6 | GNU General Public License v3. LGPLv3 incorporates the terms of GPLv3, so both texts accompany an LGPLv3 redistribution. |
| [`GoogleTest-BSD-3-Clause.txt`](licenses/third_party/GoogleTest-BSD-3-Clause.txt) | GoogleTest | Reproduced from the `v1.14.0` `LICENSE` file, including the copyright notice and disclaimer. |

The original texts are reproduced verbatim and unmodified.

### LGPLv3 obligations (informational)

The following summarizes the obligations that apply **if** Keymist distributes
binaries that include Qt. It is a summary, not legal advice; the LGPLv3 text
controls.

- Provide the complete corresponding source of the LGPL-licensed libraries used,
  or a written offer to provide it.
- Link dynamically, or otherwise keep the application a "work that uses the
  library". Statically linking Qt would bring the application under the LGPL
  unless its source is provided under the LGPL.
- Allow the user to replace and re-link the LGPL libraries and to run the
  re-linked binary.
- Provide the LGPLv3 license text and a prominent notice that Qt is used.
- Note the LGPLv3 patent clauses.

Because these obligations affect how Keymist may be distributed, the Qt
component is **flagged for additional legal review** before Keymist distributes
binaries.

## D. Development and test dependencies

These components are used to develop, build, or test Keymist. They are not part
of an application distribution unless explicitly stated.

### Test framework

| Component | Version | License (SPDX) | Distributed | Notes |
| --- | --- | --- | --- | --- |
| GoogleTest | 1.14.0 | `BSD-3-Clause` (verified) | No | Test-only; see B.2. Its license text is included because it is fetched as source. |

GoogleTest's license notices are required for a redistribution of GoogleTest
itself, not for a Keymist application distribution, because it is not linked into
the application. Keeping the license text in the repository documents the exact
license of the fetched sources and keeps the source distribution self-contained.

### Build tools

Build tools are installed by the developer or the CI image. They are not
redistributed with Keymist and therefore do not trigger attribution obligations
in a Keymist application distribution.

| Tool | Role | License (SPDX) | Distributed |
| --- | --- | --- | --- |
| CMake | Build system | `BSD-3-Clause` (verified via the project repository) | No |
| Ninja | Build tool (Linux presets) | `Apache-2.0` (verified via the project repository) | No |
| Git | Version control; read at configure time for build metadata | Not verified in this environment | No |
| MSVC (Visual Studio 2022) | Windows compiler | Proprietary (Microsoft) | No |
| GCC | Linux compiler | Not verified in this environment | No |
| Clang (optional) | Optional Linux compiler | Not verified in this environment | No |

### Continuous integration

Keymist's CI runs on GitHub-hosted runners. The actions below are used only to
build and test the project; they are not part of the product.

| Action | Role | License (SPDX) | Distributed |
| --- | --- | --- | --- |
| `actions/checkout` | Check out the repository | `MIT` (verified via the project repository) | No |
| `jurplel/install-qt-action` | Install Qt in CI | `MIT` (verified via the project repository) | No |

The Qt installed by CI is the same Qt component described in B.1.

## E. Transitive dependencies

A third-party component can pull in further third-party components. Those
transitive components have their own licenses, which are not covered by the
top-level component's license.

### Qt 6

Qt Base (which contains Core, Gui, and Widgets) bundles third-party libraries.
The `LICENSES/` directory of `qt/qtbase` tag `v6.8.3` contains the following
license files, which indicate the license terms of the bundled components:

```text
AFL-2.1  Apache-2.0  BSD-2-Clause  BSD-3-Clause  BSD-4-Clause  BSL-1.0
Bitstream-Vera  CC0-1.0  FTL  GFDL-1.3-no-invariants-only  GPL-2.0-only
GPL-2.0-or-later  GPL-3.0-only  HPND  IJG  IPL-1.0  Imlib2  LGPL-3.0-only
Libpng  PCRE2-Binary-Like-Packages-Exception  ICC-License  Lcs-Telegraphics
Qt-Commercial  SHA1-Public-Domain  Linux-syscall-note  MIT-Khronos-old
MIT-open-group  MIT  MPL-2.0  Qt-GPL-exception-1.0  SPL-1.0  Unicode-3.0
X11  Xerox  Zlib  blessing  libpng-2.0
```

These licenses cover components such as the bundled text-shaping, image, and
compression libraries (for example FreeType, HarfBuzz, libpng, zlib, and PCRE2).

**Status: incomplete.** The precise component-to-license mapping is maintained by
Qt in the `qt_attribution.json` files distributed with the Qt sources and in the
Qt documentation. It was not enumerated here because the inspected Qt
installation did not include a `LICENSES` directory to read the exact notices
from. The authoritative sources to consult are:

- the `LICENSES/` directory and `qt_attribution.json` files in the Qt sources
  for the exact version being distributed;
- Qt's "Licenses Used in Qt" documentation:
  <https://doc.qt.io/qt-6/licenses-used-in-qt.html>;
- the `sbom` directory in a Qt installation, when present.

Before Keymist distributes binaries that bundle Qt, the complete Qt third-party
notice set for the exact Qt version must be assembled and shipped with the
distribution. This remains to be investigated.

### Windows runtime component

`windeployqt` copies `D3Dcompiler_47.dll` next to the application on Windows
(see [MSVC Windows setup](docs/development/MSVC_WINDOWS_SETUP.md)). It is a
Microsoft DirectX component distributed with the Windows SDK and Qt's Windows
binaries. **Status: not verified in this environment.** Its redistribution is
governed by the Microsoft Windows SDK / DirectX terms and should be reviewed
together with the Qt notices when a Windows distribution is prepared.

### GoogleTest

GoogleTest links only the platform C++ runtime. No additional third-party
transitive components were identified for Keymist's use of it.

## F. Licensing and distribution scope

The obligations above depend on how a component is used. Keymist currently falls
into these categories:

**Repository / source distribution**

- The Keymist source repository contains no vendored third-party source code.
- There are no third-party source components to license in the repository itself.
- The required license texts for the dependencies in use are stored in
  `licenses/third_party/`.

**Build-time dependencies**

- Qt 6 (headers, libraries, and build tools `moc`, `uic`, `rcc`), GoogleTest,
  CMake, Ninja, a C++20 compiler, and Git.
- These are needed to compile and test Keymist. They are not automatically part
  of a Keymist distribution.

**Runtime distribution**

- Keymist 0.1.0 has **no** distribution or packaging configuration. The build
  installs only the `keymist` executable.
- Qt is linked dynamically and is not bundled. If a deployable folder is created
  with `windeployqt`, it would contain Qt libraries, Qt plugins, and
  `D3Dcompiler_47.dll`, and would then be subject to the LGPLv3 obligations in
  section C and the Qt notices in section E.
- No component is currently claimed to be bundled, because no packaging
  configuration proves it.

**Development and testing**

- GoogleTest, the build tools in section D, and the CI actions. These are not
  distributed with the application.

## G. Future maintenance

This document is part of the dependency integration process, not an optional
cleanup step. Update it whenever any of the following changes:

- **Adding a dependency** — add an inventory entry, verify the license from the
  component's own license file, and add the license text if required.
- **Upgrading a dependency** — re-verify the license. **Licensing can change
  between versions.** Update the version, the SPDX identifier, and the license
  text, and re-check the transitive dependencies.
- **Changing static or dynamic linking** — re-evaluate the LGPL/GPL
  implications. Static linking of an LGPL library changes the obligations.
- **Vendoring external source** — add the vendored component, preserve its
  copyright headers and license file, and record it here.
- **Bundling a runtime library** — add the library, its version, its license,
  and its required notices, and ship the notices with the distribution.
- **Changing Qt modules** — confirm each module is available under the intended
  license (some Qt add-on modules are GPL-only), and update B.1.
- **Changing packaging or distribution** — re-evaluate the whole document for the
  new distribution model and assemble the complete transitive notice set.
- **Removing a dependency** — remove its entry and its license text if no other
  component needs it.

Rules for updates:

- Verify the license from the component's own `LICENSE`, `COPYING`, `NOTICE`, or
  equivalent file for the exact version in use. Never copy a license from a
  different version.
- Do not guess copyright years or holders. If the copyright holder is unclear,
  record the component's stated notice or mark it `Not verified`.
- Use an SPDX identifier only when the identification is reliable; otherwise
  preserve the component's own license name.
- Record the exact version or revision that was inspected.

## H. Verification status and open items

Verified in this review:

- GoogleTest 1.14.0 license (`BSD-3-Clause`) — from the `v1.14.0` `LICENSE` file.
- Qt 6 SPDX identifier — from the `qglobal.h` header of `qt/qtbase` `v6.8.3`.
- Qt Base `LICENSES/` file set — from `qt/qtbase` `v6.8.3`.
- `actions/checkout` and `jurplel/install-qt-action` licenses (`MIT`) — from
  their project repositories.
- CMake (`BSD-3-Clause`) and Ninja (`Apache-2.0`) licenses — from their project
  repositories.
- The Keymist build installs only the `keymist` executable and bundles no
  third-party libraries.

Open items requiring further work or legal review:

1. **Qt licensing decision (legal review).** Choose between LGPLv3 compliance and
   a commercial Qt license before distributing binaries.
2. **Complete Qt third-party notice set.** Enumerate Qt Base's bundled
   components and their notices for the exact Qt version, and ship them with any
   Qt-bundling distribution.
3. **`D3Dcompiler_47.dll` terms.** Review the Microsoft terms for the Windows
   deployment payload.
4. **Unverified build-tool licenses.** Git, GCC, Clang, and MSVC license
   identifiers were not verified in this environment. They are not distributed
   with Keymist, but should be confirmed if a toolchain is ever redistributed.
5. **Packaging.** When an installer or archive is added, update this document and
   ship the license texts in `licenses/third_party/` with the distribution.
