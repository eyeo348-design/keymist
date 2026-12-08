# Licensing policy

This document defines how Keymist accepts, reviews, and maintains third-party
dependencies. It exists so that a future commercial distribution is not blocked
by an accidental GPL dependency, a missing notice, or an unverified license.

It follows from the evidence in [LICENSE_AUDIT.md](LICENSE_AUDIT.md). For how
dependencies are declared and pinned, see
[DEPENDENCY_MANAGEMENT.md](DEPENDENCY_MANAGEMENT.md). For the notices that ship
with the project, see [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md).

This policy is a project risk-management tool, not legal advice. Any dependency
with legal consequences must be reviewed by qualified counsel.

## 1. Scope

The policy applies to every third-party component that Keymist uses, links,
bundles, downloads, or distributes, including build tools and CI tooling when
they could end up in a distributed artifact.

It distinguishes:

- **Runtime dependencies** — linked into or loaded by the application.
- **External run-time tools** — separate executables invoked as child processes,
  not linked or bundled by Keymist. They are not Keymist dependencies in the
  linking sense, but a distribution that ships them must review them.
- **Build-time dependencies** — needed to compile, but not distributed.
- **Test-only dependencies** — used by the test suite only.
- **Development and CI tooling** — compilers, build tools, and CI actions.

The current metadata probe uses the optional external `ffprobe` executable. It is
not linked, vendored, or downloaded, and Keymist works without it by reporting a
backend-unavailable failure. A future packaging decision to redistribute a tool
binary would make that binary a distributed component subject to the same
approval, notice, and source-offer rules as a linked library.

## 2. Risk classification

| Label | Meaning | Examples |
| --- | --- | --- |
| **Low** | Permissive licenses; obligations are notice-based and easy to meet | MIT, BSD-2/3-Clause, Apache-2.0 |
| **Conditional** | Permits a proprietary application under specific compliance conditions | LGPL-2.1, LGPL-3.0 |
| **High** | May conflict with a closed-source commercial distribution | GPL-2.0, GPL-3.0, AGPL-3.0 |
| **Unverified** | License, version, or integration conditions not yet confirmed | Any component without a verified license |

These are risk-management labels, not legal judgments. A Low-risk dependency can
still carry attribution or patent obligations.

## 3. Preferred licenses

Prefer, in order:

1. **MIT, BSD-2-Clause, BSD-3-Clause, ISC** — permissive, notice-only.
2. **Apache-2.0** — permissive, with an explicit patent grant; requires keeping
   the `NOTICE` file if present.
3. **Public domain / CC0** — no obligations.

Preferred licenses may be added with the standard approval process (section 5)
and must be recorded in `THIRD_PARTY_NOTICES.md`.

## 4. Conditionally accepted licenses

**LGPL-2.1 and LGPL-3.0** are acceptable only when all of the following hold:

- The library is **dynamically linked** (no static linking without a commercial
  license).
- Keymist does **not** modify the library, or any modifications are published.
- The required license texts and notices are shipped.
- The corresponding source of the exact library version is provided, or a
  written offer is made.
- Users can replace and re-link the library.
- Any "installation information" requirement (LGPLv3 §4) is assessed for the
  distribution model.

Each LGPL dependency requires a documented decision that these conditions are
met. A conditional dependency is not automatically approved just because it is
LGPL.

## 5. Restricted and prohibited licenses

**GPL-2.0, GPL-3.0, and AGPL-3.0** are **restricted**. They must not be added to
a target that is distributed as part of proprietary Keymist, because linking them
would make the combined work GPL (or AGPL) and would prevent a closed-source
distribution.

A restricted license may be approved only if:

- the component is used in a clearly separated, non-distributed tool, or
- the whole affected work is deliberately released under a compatible license,
  with explicit maintainer approval.

**AGPL** additionally imposes a network-use source-disclosure obligation and is
treated as incompatible with the intended model.

**`--enable-nonfree`-style unredistributable components** are prohibited in any
distributed build.

## 6. Dependency approval requirements

Every new dependency must be approved and recorded before it is merged. Record:

1. **Name.**
2. **Exact version or immutable commit.**
3. **Official source** (project URL and the tag or hash used).
4. **License**, verified from the component's own license file for that version.
5. **SPDX identifier**, only when the identification is reliable.
6. **Risk label** (section 2).
7. **Purpose** and the module that needs it.
8. **Required, optional, or test-only.**
9. **Build-time, runtime, or both.**
10. **Linking model** (static or dynamic).
11. **Whether it is distributed.**
12. **Transitive dependencies** and their licenses (section 9).
13. **Patent or codec implications** (section 10).
14. **Required notices** and where their license texts are stored.

A dependency without a verified license is marked **Unverified** and may not be
merged into a distributed target.

## 7. License verification requirements

- Verify the license from the component's own `LICENSE`, `COPYING`, `NOTICE`, or
  equivalent file, for the exact version in use.
- Do not copy a license from a different version.
- Do not guess copyright years or holders. If unknown, record `Not verified`.
- Use an SPDX identifier only when the identification is reliable; otherwise use
  the component's own license name.
- Record the exact version or revision that was inspected.
- Automated scanners (section 12) are a starting point, not final verification.

## 8. Version upgrade review

Re-verify the license on **every** version upgrade:

- Licensing can change between versions.
- Re-check the SPDX identifier, the license text, and the transitive
  dependencies.
- Update `THIRD_PARTY_NOTICES.md` and the version pins.
- If the new version changes the license or adds a restricted component, treat
  it as a new dependency and require approval.

## 9. Static and dynamic linking review

- **Dynamic linking** is the default for LGPL and runtime dependencies.
- **Static linking** of an LGPL library generally requires publishing the
  application's own source under the LGPL, or using a commercial license. It must
  be explicitly approved and documented.
- **Static linking of a GPL library** makes the combined work GPL and is not
  permitted for proprietary Keymist.
- Test-only and build-only dependencies may be statically linked because they
  are not distributed.

## 10. Transitive dependency review

- A dependency's license does not cover its transitive dependencies.
- Identify the transitive components of any runtime dependency before shipping.
- For Qt and FFmpeg, use the upstream attribution data:
  - Qt: `qt_attribution.json` files, the `LICENSES/` directory, the SBOM (Qt
    6.8+), and <https://doc.qt.io/qt-6/licenses-used-in-qt.html>.
  - FFmpeg: the configure line, the enabled external libraries, and
    `LICENSE.md`.
- If the complete transitive set cannot be determined, mark it **incomplete** and
  do not ship a binary until it is resolved.

## 11. Patent review requirements

- Patent licensing is separate from copyright licensing.
- Any dependency that implements a codec or a patented standard (for example
  H.264/AVC, HEVC, MPEG-4) requires a separate, jurisdiction-specific patent
  review before commercial distribution.
- An LGPL or permissive license does not resolve patent obligations.
- Record codec usage and mark the patent question as requiring legal review.

## 12. Automated compliance checks (recommended, minimal)

The build and dependency structure can support lightweight checks without a
large framework:

- **Dependency inventory from CMake.** The version pins in
  `cmake/Dependencies.cmake` are the single source of truth; a small script or a
  future CMake target can print them for a manual diff against
  `THIRD_PARTY_NOTICES.md`. This is the simplest and most maintainable option for
  the current project size.
- **SPDX SBOM generation.** CMake 3.30+ can emit a build SBOM via
  `CMAKE_EXPORT_BUILD_DATABASE`. This could later produce an SPDX file for
  releases. It requires a recent CMake and is optional.
- **REUSE / ScanCode.** Full REUSE compliance or ScanCode scanning is heavier
  than Keymist needs today. If adopted, limit it to reporting, and never treat a
  scanner's result as final legal verification.

Do not introduce a large compliance framework without justification. The current
priority is an accurate, hand-maintained `THIRD_PARTY_NOTICES.md`.

## 13. Qt-specific policy

- **Use only Qt Base modules** (Core, Gui, Widgets) under **LGPLv3**, dynamically
  linked, unmodified, unless a commercial license is chosen.
- **Never add a GPL-only Qt module** without explicit approval and a separate
  licensing decision. The current GPL-only list is in
  [LICENSE_AUDIT.md](LICENSE_AUDIT.md) section 3.D.
- Qt build tools (`moc`, `uic`, `rcc`) are covered by the Qt GPL Exception 1.0
  and may be used to build proprietary applications.
- A Qt **commercial license** is optional and is required only for static
  linking, GPL-only modules, or avoiding the LGPL obligations.
- Re-check the module license list whenever the Qt version changes.

## 14. FFmpeg-specific policy

Until FFmpeg is integrated, this policy governs the plan:

- Prefer an **LGPL-compatible** build: no `--enable-gpl`, no `--enable-nonfree`.
- Prefer **shared libraries** for distribution.
- Decide `--enable-version3` deliberately based on the external libraries needed.
- Do not enable GPL external libraries (libx264, libx265, libxvid, and similar).
- Preserve the exact FFmpeg source, the configure line, and any patches.
- Ship FFmpeg's license texts and copyright notices, plus the notices of every
  enabled external library.
- Include the FFmpeg attribution text in the about box and download pages, and
  mention FFmpeg in the EULA.
- Treat codec patents as requiring separate legal review.

This policy must be validated against the exact FFmpeg version before integration.
See [LICENSE_AUDIT.md](LICENSE_AUDIT.md) section 4.

## 15. Required notices updates

- Every added, upgraded, removed, or newly bundled dependency requires an update
  to [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md) in the same change.
- License texts are stored in `licenses/third_party/`.
- A dependency is not considered integrated until its notice entry exists.
- Do not list a planned dependency as currently integrated.

## 16. Where this fits in the workflow

1. Propose the dependency and record the fields in section 6.
2. Verify the license (section 7) and classify the risk (section 2).
3. Get maintainer approval for anything Conditional, High, or Unverified.
4. Add the version pin and discovery to `cmake/Dependencies.cmake` (or
   `cmake/TestDependencies.cmake` for tests).
5. Add the notices entry and license text.
6. Re-verify on every version upgrade.
