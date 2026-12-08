# Third-party license audit

This is Keymist's third-party license audit. It examines the dependencies the
project actually uses, evaluates the planned FFmpeg media backend, and records
the licensing conditions that affect a future commercial distribution.

It is an **audit and planning document**, not legal advice and not a compliance
guarantee. Licensing decisions with legal consequences must be confirmed by
qualified counsel. Where a conclusion depends on an interpretation, it is marked
as requiring legal review.

Related documents:

- [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md) — the notices and
  license texts shipped with the project.
- [`LICENSING_POLICY.md`](LICENSING_POLICY.md) — the dependency acceptance
  policy that follows from this audit.
- [`DEPENDENCY_MANAGEMENT.md`](DEPENDENCY_MANAGEMENT.md) — how dependencies are
  declared, pinned, and discovered.

## 1. Executive summary

Keymist has three dependencies today. Only one, **Qt 6**, affects the license of
a distributed application.

| Component | Role | License | Risk label |
| --- | --- | --- | --- |
| Qt 6 Core, Gui, Widgets | GUI and application framework, dynamically linked | `LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only` | Conditional |
| GoogleTest 1.14.0 | Tests only, not distributed | `BSD-3-Clause` | Low |
| Threads | Platform runtime | Platform runtime, not a third-party component | Low |

Key findings:

- **Qt Base (Core, Gui, Widgets) is available under LGPLv3**, GPLv2/GPLv3, or a
  commercial license. A proprietary Keymist can use Qt under LGPLv3 if it meets
  the LGPLv3 obligations. No commercial Qt license is required by the current
  architecture. This is a licensing choice, not a technical limitation.
- **Qt has GPL-only modules.** Keymist uses none of them. Future modules must be
  checked before they are added, because a GPL-only module would force the whole
  application under the GPL for open-source use.
- **Qt's build tools** (`moc`, `uic`, `rcc`) are GPLv3 with the Qt GPL Exception
  1.0, which explicitly permits developing proprietary applications with them.
- **FFmpeg is not integrated.** A future LGPL-compatible build (no
  `--enable-gpl`, no `--enable-nonfree`, dynamic linking, source distribution) is
  the recommended path. Enabling GPL components would make the resulting FFmpeg
  GPL and, in a linked application, would pull Keymist under the GPL.
- **Patents are a separate problem from copyright.** Codec patents (H.264,
  HEVC, MPEG) are not resolved by choosing an LGPL FFmpeg build and require
  jurisdiction-specific review.
- **No third-party library is currently distributed.** The build installs only
  the `keymist` executable. The Qt LGPL obligations become concrete only when a
  distributable package that bundles Qt is created.

## 2. Repository dependency inventory

Verified from the repository configuration (see
[DEPENDENCY_MANAGEMENT.md](DEPENDENCY_MANAGEMENT.md) and `cmake/`):

| Component | Version | Source | Role | Linking | Distributed | License text |
| --- | --- | --- | --- | --- | --- | --- |
| Qt 6 (Core, Gui, Widgets) | 6.8.3 inspected; project minimum 6.5 | <https://www.qt.io/download> | Build + runtime | Dynamic | No (not bundled by the build) | `licenses/third_party/LGPL-3.0-only.txt`, `GPL-3.0-only.txt` |
| GoogleTest | 1.14.0 (`v1.14.0`) | <https://github.com/google/googletest> | Test only | Static (test executables only) | No | `licenses/third_party/GoogleTest-BSD-3-Clause.txt` |
| Threads | Platform | Platform toolchain | Build + runtime | Platform | No | Not applicable |
| Git | Any | Local install | Build-time tool (commit metadata) | Not linked | No | Not applicable |
| CMake | Any (3.21+) | <https://cmake.org> | Build tool | Not linked | No | Not applicable |
| Ninja | Any | <https://ninja-build.org> | Build tool (Linux presets) | Not linked | No | Not applicable |
| MSVC / GCC / Clang | Toolchain | Vendor | Compiler | Not linked | No | Not applicable |
| `actions/checkout`, `jurplel/install-qt-action` | CI | GitHub | CI tooling | Not linked | No | Not applicable |
| **FFmpeg** | **Not integrated** | <https://ffmpeg.org> | **Planned media backend** | Planned | No | Not yet applicable |

Repository facts:

- `cmake/Dependencies.cmake` requests `find_package(Qt6 ... COMPONENTS Core Gui
  Widgets)` and links `Qt6::Widgets`. Qt Gui and Qt Core arrive transitively
  through Qt Widgets.
- `cmake/TestDependencies.cmake` resolves GoogleTest only when
  `KEYMIST_BUILD_TESTS=ON`.
- There is no vendored third-party source in the repository.
- The only install rule is `install(TARGETS keymist RUNTIME ...)`, which installs
  the executable and no libraries.
- FFmpeg is referenced only as a planned module boundary (`src/media`), not as a
  build dependency.

## 3. Qt licensing analysis

### A. Qt licensing model

Qt is offered under three routes (verified from
<https://doc.qt.io/qt-6/licensing.html>):

- **Commercial** — for proprietary development without LGPL/GPL obligations.
- **LGPLv3** — for applications that can meet the LGPLv3 conditions.
- **GPLv3** (and GPLv2 for some modules) — for open-source applications.

Qt also contains third-party code under its own licenses
(<https://doc.qt.io/qt-6/licenses-used-in-qt.html>), and from Qt 6.8 provides an
SPDX 2.3 software bill of materials.

**Do not assign one license to the whole Qt installation.** The license depends
on the module.

### B. Modules actually used

| Module | Used for | Open-source license | Notes |
| --- | --- | --- | --- |
| Qt Core | Application object, event loop, strings, files | LGPL-3.0-only / GPL-2.0-only / GPL-3.0-only / commercial | Part of Qt Base. SPDX verified from `qglobal.h` in `qt/qtbase` `v6.8.3`: `LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only`. |
| Qt Gui | Window system integration, high-DPI, fonts | Same as Qt Core | Part of Qt Base. |
| Qt Widgets | `QMainWindow`, widgets, layouts | Same as Qt Core | Part of Qt Base. |

Qt Multimedia, Qt Network, Qt WebEngine, and every other module are **not used**
and must not be assumed to be available under the same terms until reviewed.
Note that `windeployqt` may copy `Qt6Network.dll` on Windows because Qt platform
plugins depend on it; that is a packaging detail of Qt, not a Keymist module
dependency.

Third-party dependencies inside Qt Base (for example the bundled text-shaping,
image, and compression libraries) are documented by Qt and are listed in
section 6 and in `THIRD_PARTY_NOTICES.md`. They must be included when Qt is
redistributed.

### C. LGPLv3 compliance requirements

If Keymist uses Qt under LGPLv3, the following are the relevant obligations
(summarized from
<https://www.qt.io/development/open-source-lgpl-obligations>; the license text
controls):

- **Corresponding source.** Provide the complete corresponding source of the Qt
  libraries used, including any modifications, or a written offer to provide it.
  This applies even if Qt is unmodified.
- **Modifications.** Publish any changes made to the Qt libraries.
- **License texts and notices.** Ship the LGPLv3 text, and because LGPLv3
  incorporates GPLv3, the GPLv3 text. Display a prominent notice that Qt is used
  and inform users of their rights.
- **Dynamic linking.** Dynamic linking keeps the application a "work that uses
  the library" and is the practical way to keep Keymist's own source proprietary.
  Dynamic linking alone is **not** sufficient: the source-offer, notice, and
  relinking conditions still apply.
- **Relinking.** Users must be able to replace the Qt libraries and run the
  re-linked application. This requires the application to load Qt dynamically and
  not to prevent library replacement.
- **Installation information (LGPLv3 §4).** If the application is a "User
  Product", sufficient installation information must be provided so users can run
  a modified version. For a desktop application distributed as a normal
  executable, this is generally about not locking the libraries down, but the
  exact requirement needs legal review for each distribution model.
- **Static linking.** Statically linking Qt removes the dynamic-linking
  protection and would require providing Keymist's own source under the LGPL
  (or a commercial license). **Static linking of Qt is not compatible with a
  closed-source Keymist unless a commercial Qt license is used.**

For Keymist, the practical LGPLv3 route is: dynamic linking, ship the LGPLv3 and
GPLv3 texts, ship Qt's source (or a written offer), include the Qt attribution
notice, and do not obstruct library replacement.

### D. GPL-only Qt modules

The current Qt documentation lists the following modules as available under
**GPLv3 only** for open-source users (verified from
<https://doc.qt.io/qt-6/licensing.html>; re-check the list for the exact Qt
version in use):

```text
Qt Canvas Painter      Qt CoAP               Qt Graphs
Qt GRPC                Qt HTTP Server        Qt Lottie Animation
Qt MQTT                Qt Network Authorization
Qt Qml Compiler        Qt Quick 3D           Qt Quick 3D Physics
Qt Quick Timeline      Qt Virtual Keyboard   Qt Wayland Compositor
```

None of these is used by Keymist. Adding any of them would force a GPL licensing
decision for the whole application. They must not be introduced without explicit
approval and a separate licensing decision.

Qt **tools and utilities** (`moc`, `uic`, `rcc`, and similar) are GPLv3 with the
**Qt GPL Exception 1.0** for open-source users, or commercial. The exception
explicitly permits creating and distributing a larger work that contains the
tools' output under terms of the developer's choice (verified from
<https://doc.qt.io/qt-6/qt-gpl-exception-1-0.html>). Using `moc`, `uic`, and
`rcc` therefore does **not** impose the GPL on Keymist.

### E. Qt commercial license

A commercial Qt license would be appropriate if Keymist:

- wants to static-link Qt, or
- cannot or does not want to meet the LGPLv3 source-offer, notice, and relinking
  conditions, or
- needs a GPL-only module (commercial licensees receive all modules under one
  commercial license), or
- needs commercial support or indemnification.

It avoids the LGPL source-distribution, relinking, and notice obligations. The
trade-off for a small independent developer is cost and per-seat terms.

**The current Keymist architecture does not require a commercial license.** It
uses only Qt Base modules, dynamically linked, with no modifications to Qt, which
is the scenario LGPLv3 is designed for. The decision to buy a commercial license
is a business and legal choice, not a technical requirement.

Do not mix commercial and open-source Qt licensing arrangements without verifying
the applicable terms with The Qt Company.

## 4. FFmpeg licensing analysis

FFmpeg is **not linked or bundled**. The implemented metadata probing system
runs an optional external `ffprobe` executable as a child process and parses its
JSON output. That keeps FFmpeg code out of the Keymist binary and means the
LGPL relocation, relinking, and source-offer obligations that would follow from
linking do not apply to Keymist itself. The external tool remains a separate
work with its own license; if a distribution later ships a tool binary, that
binary's exact build and license must be audited separately. See
[Media probing](../architecture/MEDIA_PROBING.md) for the runtime boundary.

This section evaluates a possible future library integration. Nothing here
authorizes adding FFmpeg as a linked dependency or enabling GPL or nonfree
features.

### A. Base license

Verified from <https://ffmpeg.org/legal.html> and FFmpeg's `LICENSE.md`:

- Most files are **LGPL v2.1 or later**; some files are MIT/BSD-style; in
  combination FFmpeg is LGPL v2.1+.
- Optional parts are **GPL v2 or later**, activated only by `--enable-gpl`. If
  enabled, FFmpeg's license becomes GPL v2+.
- `--enable-version3` upgrades the (L)GPL to version 3.
- `--enable-nonfree` allows components whose licenses are incompatible with the
  (L)GPL; the resulting binary becomes **unredistributable**.
- FFmpeg is **not** available under proprietary terms, even for payment.

Three build classes:

| Build | Configure flags | Resulting license | Suitable for proprietary Keymist |
| --- | --- | --- | --- |
| LGPL build | default (no `--enable-gpl`, no `--enable-nonfree`) | LGPL v2.1+ | Yes, with LGPL compliance |
| GPL build | `--enable-gpl` | GPL v2+ | Only if Keymist is GPL |
| Nonfree build | `--enable-nonfree` | Unredistributable | No |

### B. Build configuration implications

- `--enable-gpl` pulls in GPL parts and, when FFmpeg is linked into Keymist,
  makes the combined work subject to the GPL. It is incompatible with a
  proprietary Keymist.
- `--enable-nonfree` makes the binary unredistributable. It must never be used
  for a distributed build.
- `--enable-version3` moves the (L)GPL to version 3. It is required to combine
  FFmpeg with LGPLv3 or Apache-2.0 external libraries (for example gmp,
  libaribb24, liblensfun, mbedTLS), and it changes which license text applies.
- **External libraries change the license.** FFmpeg's own documentation lists:
  - GPLv2 libraries (for example **libx264, libx265, libxvid**, avisynth, frei0r,
    librubberband) require `--enable-gpl`.
  - LGPLv3 libraries (gmp, libaribb24, liblensfun) require `--enable-version3`.
  - Apache-2.0 libraries (mbedTLS and others) require `--enable-version3`.
  - FDK AAC and OpenSSL are incompatible with the GPL and require
    `--enable-nonfree`.
- **Static vs shared.** Distributing FFmpeg as shared libraries keeps Keymist a
  "work that uses the library" under the LGPL, matching the Qt model. Static
  linking removes that protection and, like Qt, would require providing
  Keymist's own source under the LGPL.

The presence or absence of `--enable-gpl` alone is not sufficient evidence of a
compliant build. Every enabled external library and component must be checked.

### C. Recommended initial FFmpeg policy (proposed)

This is a proposal to be validated against the exact FFmpeg version and configure
line when integration begins:

1. Prefer an **LGPL-compatible** build. Do not pass `--enable-gpl`.
2. Do not pass `--enable-nonfree`.
3. Decide `--enable-version3` deliberately, based on which external libraries are
   needed; if used, ship the LGPLv3/GPLv3 texts.
4. Prefer **shared libraries** for distribution.
5. Distribute the exact FFmpeg source corresponding to the distributed binaries,
   with a `git diff` of any changes and the configure line in a text file.
6. Preserve FFmpeg's license texts and copyright notices, and the notices of any
   external library compiled into the build.
7. Document all patches and modifications.
8. Do not distribute GPL-enabled external codec libraries (libx264, libx265,
   libxvid, and similar).
9. Include the FFmpeg attribution text in the about box and on download pages,
   and mention FFmpeg in the EULA.
10. Re-check the component list for the exact FFmpeg version before shipping.

### D. Patent and codec considerations

Patent licensing is **separate** from copyright licensing. An LGPL FFmpeg build
does not resolve patent obligations.

FFmpeg's legal page notes that H.264/AVC and MPEG-4 standards carry statements
about possible patent rights, that patent law varies by jurisdiction, and that
commercial products using patented technologies have been pursued for licensing
fees (notably by MPEG LA for MPEG-related technologies).

Implications for Keymist:

- Shipping H.264, HEVC, or MPEG codec functionality in a commercial product may
  require patent licenses in some jurisdictions, independent of FFmpeg's
  copyright license.
- This must be reviewed per codec and per jurisdiction before commercial
  distribution of any codec.
- **Mark all codec patent questions as requiring separate, jurisdiction-specific
  legal review.** They are out of scope for this copyright audit.

### E. Current probing decision (implemented)

The metadata probing task chose the external-process route:

- Keymist builds and runs with no FFmpeg headers, libraries, or bundled
  binaries. The CMake target has no FFmpeg dependency.
- `FfprobeBackend` invokes an executable named by configuration (default
  `ffprobe`, resolved through `PATH`) as a child process with an argument vector,
  never through a shell.
- The tool is optional. A missing executable is a structured
  `BackendUnavailable` / `BackendInitializationFailed` failure, not a startup
  failure.
- No FFmpeg license text is copied into Keymist because no FFmpeg code is
  distributed. This is correct for the current repository and would change the
  moment a tool binary is packaged with the application.
- If Keymist later bundles ffprobe, the distributor must identify the exact
  binary, its configure line, its license (LGPL vs GPL), and satisfy the
  corresponding notice, source, and replacement obligations. That is a new
  review, not an automatic continuation of this decision.
- Patent obligations for codecs remain independent and unresolved.

This is a risk-management decision and not legal advice. Distributing a
commercial build that includes any FFmpeg component requires counsel review.

## 5. GoogleTest licensing analysis

Verified from the `LICENSE` file of the `v1.14.0` sources
(<https://github.com/google/googletest>):

| Field | Value |
| --- | --- |
| License | BSD 3-Clause "New" or "Revised" License |
| SPDX identifier | `BSD-3-Clause` |
| Copyright holder | Copyright 2008, Google Inc. |
| Role | Test only |
| Distributed with Keymist | No — not linked into any shipped target |
| Redistribution condition | For a binary redistribution of GoogleTest itself, reproduce the copyright notice, the list of conditions, and the disclaimer |

Because GoogleTest is used only to build and run the test suite and is not linked
into the application, its notice is not required in a Keymist application
distribution. Its license text is kept in the repository because the sources are
fetched, which documents the exact license of the fetched revision.

## 6. Other dependency analysis

| Dependency | License | Risk | Notes |
| --- | --- | --- | --- |
| Threads (`Threads::Threads`) | Platform runtime | Low | Part of the OS/compiler runtime; not a third-party redistributable. |
| CMake | `BSD-3-Clause` (verified via project repository) | Low | Build tool, not distributed. |
| Ninja | `Apache-2.0` (verified via project repository) | Low | Build tool, not distributed. |
| Git | Not verified in this environment | Unverified | Build-time tool, not distributed. |
| MSVC | Proprietary (Microsoft) | Unverified | Compiler, not distributed. |
| GCC | Not verified in this environment | Unverified | Compiler, not distributed. |
| Clang | Not verified in this environment | Unverified | Optional compiler, not distributed. |
| `actions/checkout` | `MIT` (verified via project repository) | Low | CI only, not distributed. |
| `jurplel/install-qt-action` | `MIT` (verified via project repository) | Low | CI only, not distributed. |
| Qt Base bundled third-party code | Mixed permissive/LGPL/GPL texts | Unverified | See below. |
| `D3Dcompiler_47.dll` (Windows deployment) | Microsoft SDK/DirectX terms | Unverified | Copied by `windeployqt`; review with the Qt notices. |

### Qt Base transitive components

Qt Base bundles third-party libraries. The `LICENSES/` directory of
`qt/qtbase` `v6.8.3` contains license files including AFL-2.1, Apache-2.0,
BSD-2/3/4-Clause, BSL-1.0, Bitstream-Vera, CC0-1.0, FTL, GPL-2.0, GPL-3.0,
HPND, IJG, IPL-1.0, Imlib2, LGPL-3.0, Libpng, MIT, MPL-2.0, PCRE2 exception,
Unicode-3.0, X11, Xerox, Zlib, and others. These cover components such as the
bundled text-shaping, image, and compression libraries.

**Status: incomplete.** The precise component-to-license mapping is maintained in
Qt's `qt_attribution.json` files and its "Third-Party Code Used in Qt" page. The
complete notice set must be assembled for the exact Qt version when Qt is
bundled for distribution. This is not a blocker while Keymist ships no binaries.

### Planned dependencies

The architecture documents only **FFmpeg** as a planned media dependency
(`src/media`). No other library is named. Any other candidate (for example an
audio I/O library, a JSON library, or an image library) must go through the
policy in [LICENSING_POLICY.md](LICENSING_POLICY.md) before it is added.

## 7. Linking and redistribution implications

| Component | Linking model | Consequence |
| --- | --- | --- |
| Qt 6 | Dynamic | LGPLv3 obligations apply to a distribution; Keymist source stays proprietary. |
| GoogleTest | Static, test-only | Not distributed; no application obligation. |
| FFmpeg (planned) | Shared recommended | LGPL obligations apply; Keymist source stays proprietary. |
| FFmpeg (planned) | Static | Would require providing Keymist source under LGPL unless GPL is chosen. |

General rules:

- **Dynamic linking is necessary but not sufficient** for LGPL compliance. Source
  offers, notices, and relinking rights still apply.
- **Static linking of an LGPL library** generally requires providing the
  application's own source under the LGPL.
- **Any GPL component linked into Keymist** makes the combined work GPL and
  prevents a proprietary distribution.
- Keymist currently **distributes nothing**. All obligations in this section
  become concrete only when a distributable package is created.

## 8. Commercial distribution scenarios

These scenarios describe licensing conditions. They are not legal conclusions.

### Scenario A — Proprietary Keymist + Qt LGPL + FFmpeg LGPL

Potentially viable, subject to conditions:

- Keymist keeps its source proprietary.
- Qt and FFmpeg are dynamically linked and unmodified.
- Ship LGPLv3 (and GPLv3, incorporated by LGPLv3) and LGPLv2.1 texts, plus all
  third-party notices of Qt and FFmpeg.
- Provide the corresponding source of the exact Qt and FFmpeg binaries used
  (or a written offer), including build configuration and patches.
- Allow users to replace and re-link the libraries.
- Include attribution notices (Qt notice; FFmpeg about-box and EULA text).
- Do not enable FFmpeg `--enable-gpl` or `--enable-nonfree`.
- Unresolved: LGPLv3 "installation information" applicability, codec patents.

### Scenario B — Proprietary Keymist + Qt LGPL + FFmpeg GPL-enabled

High risk:

- Enabling `--enable-gpl` makes FFmpeg GPL, and linking it into Keymist makes the
  combined work GPL. A proprietary distribution would violate the GPL.
- Options: do not enable GPL; use a commercial FFmpeg alternative; or release
  Keymist under the GPL.
- GPL-enabled external codec libraries (libx264, libx265, libxvid) have the same
  effect.
- Unresolved: whether any needed codec is available without GPL components.

### Scenario C — Proprietary Keymist + Commercial Qt + LGPL FFmpeg

- The commercial Qt license removes the Qt LGPL obligations.
- **FFmpeg's LGPL obligations remain unchanged**: source distribution, notices,
  dynamic linking, attribution, and no GPL/nonfree flags.
- Codec patent questions remain unchanged.
- Unresolved: whether the cost of commercial Qt is justified by the remaining
  benefits (for example static linking or GPL-only modules).

### Scenario D — Fully open-source Keymist

- If Keymist is released under a GPL-compatible license, GPL-enabled FFmpeg and
  GPL-only Qt modules become usable, simplifying some choices.
- The LGPL/GPL source and notice obligations still apply to the third-party
  components themselves.
- Patent considerations are unchanged.
- The project's own license decision is currently open (see `LICENSE`).

## 9. Patent considerations

- Copyright licensing and patent licensing are separate concerns.
- FFmpeg's legal page states that H.264 and MPEG-4 standards may involve patent
  rights, that patent law varies by jurisdiction, and that commercial users of
  patented technologies have been pursued for licensing fees.
- Shipping codec functionality in a commercial product may require patent
  licenses in some jurisdictions, regardless of FFmpeg's copyright license.
- **All codec patent questions require separate, jurisdiction-specific legal
  review.** They cannot be resolved by build flags or license choices.

## 10. Identified risks

| ID | Risk | Severity | Mitigation |
| --- | --- | --- | --- |
| R1 | Qt LGPLv3 obligations not met when distributing binaries | High if unmet | Follow the LGPLv3 checklist before any distribution; keep dynamic linking; legal review. |
| R2 | A GPL-only Qt module is added accidentally | High | Keep the GPL-only module list in the policy; require approval for new Qt modules. |
| R3 | FFmpeg built with `--enable-gpl` and linked into proprietary Keymist | High | Enforce the FFmpeg policy: no `--enable-gpl`, no `--enable-nonfree`. |
| R4 | FFmpeg built with `--enable-nonfree` | High | Prohibit; such binaries are unredistributable. |
| R5 | Static linking of Qt or FFmpeg | High | Require dynamic linking unless a commercial license is used. |
| R6 | Codec patent exposure | High (unknown) | Separate jurisdiction-specific patent review. |
| R7 | Qt bundled third-party notices not shipped | Medium | Assemble the full Qt notice set for the exact version before shipping. |
| R8 | `D3Dcompiler_47.dll` terms not reviewed | Medium | Review with the Qt notices for Windows distributions. |
| R9 | A dependency's license changes on upgrade | Medium | Re-verify licenses on every version upgrade (policy requirement). |
| R10 | Build-tool licenses unverified | Low | Not distributed; verify if a toolchain is ever redistributed. |
| R11 | Qt LGPLv3 "installation information" applicability unclear | Medium | Legal review of the distribution model. |

## 11. Unverified information

- The GPL-only Qt module list is taken from the current Qt documentation and
  should be re-checked for the exact Qt version in use.
- The complete Qt Base third-party component-to-license mapping was not
  enumerated; only the set of license files present in `qt/qtbase` `v6.8.3` was
  recorded.
- `D3Dcompiler_47.dll` redistribution terms were not verified.
- Git, GCC, Clang, and MSVC license identifiers were not verified in this
  environment (all non-distributed build tools).
- FFmpeg's exact future version, configure line, and enabled components are not
  yet decided.
- No codec patent position was assessed.

## 12. Recommended decisions

1. **Use Qt under LGPLv3** for the current architecture (dynamic linking, no Qt
   modifications, Qt Base modules only). Treat a commercial Qt license as a
   future option, not a requirement.
2. **Never add a GPL-only Qt module** without a separate, approved licensing
   decision.
3. **Adopt the FFmpeg policy** in section 4.C as the starting point, to be
   validated against the exact version when integration begins.
4. **Keep dynamic linking** for Qt and (planned) FFmpeg.
5. **Resolve the Keymist project license** before any public release, because it
   affects the FFmpeg and Qt options.
6. **Assemble the complete third-party notice set** (Qt, its bundled components,
   FFmpeg when added) before shipping any binary.
7. **Commission a jurisdiction-specific patent review** before shipping codecs.
8. **Obtain legal review** of the LGPLv3 distribution model, including
   "installation information" and relinking, before a commercial release.

## 13. References

Authoritative sources used in this audit:

- Qt licensing: <https://doc.qt.io/qt-6/licensing.html>
- Qt LGPL/GPL obligations: <https://www.qt.io/development/open-source-lgpl-obligations>
- Qt open-source licensing FAQ: <https://www.qt.io/faq/qt-open-source-licensing>
- Qt GPL Exception 1.0: <https://doc.qt.io/qt-6/qt-gpl-exception-1-0.html>
- Third-party code used in Qt: <https://doc.qt.io/qt-6/licenses-used-in-qt.html>
- Qt SBOM (SPDX 2.3): <https://doc.qt.io/qt-6/sbom.html>
- FFmpeg legal and license: <https://ffmpeg.org/legal.html>
- FFmpeg license file: <https://github.com/FFmpeg/FFmpeg/blob/master/LICENSE.md>
- GoogleTest license: <https://github.com/google/googletest/blob/main/LICENSE>
- GNU LGPLv3: <https://www.gnu.org/licenses/lgpl-3.0.html>
- GNU GPLv3: <https://www.gnu.org/licenses/gpl-3.0.html>

Repository sources inspected:

- `cmake/Dependencies.cmake`, `cmake/TestDependencies.cmake`
- `src/core/CMakeLists.txt`, `src/ui/CMakeLists.txt`, `src/app/CMakeLists.txt`
- `.github/workflows/ci.yml`
- `THIRD_PARTY_NOTICES.md`, `licenses/third_party/`
- `docs/development/DEPENDENCY_MANAGEMENT.md`
