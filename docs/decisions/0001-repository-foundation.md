# 0001 — Repository foundation

- **Status:** Accepted
- **Date:** 2026-11-25
- **Scope:** Version 0.1.0

## Context

Keymist is a new, independent video editor for Windows and Linux. Development
starts from an empty repository, so the first task is a build and repository
foundation that does not commit to domain design prematurely. The foundation
must be buildable, portable, and easy to extend, without borrowing code or
structure from unrelated projects.

## Decision

### Language and compiler settings

Use C++20 with `CMAKE_CXX_EXTENSIONS OFF`. C++20 provides concepts, `std::span`,
`std::format`, and other facilities that keep platform code simple. Language
extensions are disabled so builds remain portable between MSVC, GCC, and Clang.

### Build system

Use CMake 3.21 or newer as the single build system. CMake is the common choice
for Qt 6 and integrates with the Visual Studio and Ninja generators without
maintaining parallel project files. The root file defines global settings and
delegates targets to `src/`, which keeps future modules independent.

### User interface

Use Qt 6 Widgets rather than QML. The editor is a desktop tool with dense,
keyboard-driven controls, and Widgets is mature and stable on both target
platforms. Qt 6.5 is the minimum supported version; 6.8 LTS is recommended.

### Repository layout

Group source code by responsibility (`app`, `core`, `media`, `timeline`,
`effects`, `audio`, `project`, `ui`) from the start, but create no placeholder
source files or CMake targets. Empty directories are documented as planned
modules and tracked with `.gitkeep`.

### Media processing

FFmpeg is the intended media backend, but it is not integrated in 0.1.0. The
project must decide on a specific FFmpeg build and licensing model before the
first media code is written.

### Licensing

No project license has been selected. `LICENSE` is an explicit placeholder that
reserves all rights; it is not an open-source license. This is a deliberate
open decision, not an oversight.

## Alternatives considered

- **QML instead of Widgets:** better animation and styling, but a weaker fit for
  a dense, keyboard-centric desktop editor and less predictable native behavior.
- **Meson or Bazel:** viable, but less common in the Qt/C++ ecosystem and would
  add migration work for contributors and IDE integration.
- **`src/CMakeLists.txt` per module from the start:** cleaner in theory, but it
  would create empty targets that do nothing and imply progress that does not
  exist.
- **Choosing a license now:** premature. Distribution and dependency decisions
  (especially FFmpeg) affect which license is viable.

## Consequences

- Building requires a C++20 compiler and a Qt 6.5+ Widgets kit; the build fails
  clearly when Qt is unavailable.
- The repository contains one executable target, `keymist`, which opens a
  placeholder window and is not the editor interface.
- FFmpeg and all editor functionality remain out of scope for 0.1.0.
- The license question must be resolved before any public release or external
  contribution is accepted, and before FFmpeg is linked into a distributed
  binary.

## Follow-up decisions

- Project license and contribution terms.
- FFmpeg build, linkage, and distribution strategy.
- Project file format.
- Threading and rendering model.
