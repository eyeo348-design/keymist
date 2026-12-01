# Contributing to Keymist

Thank you for your interest in Keymist. The project is at an early stage, so
please keep changes small, focused, and easy to review.

## Before you start

- For anything larger than a small fix, open an issue or start a discussion
  first so the approach can be agreed on before code is written.
- Do not add editing, rendering, or other product features to a
  repository-maintenance change.
- Keymist targets Windows and Linux with C++20, Qt 6 Widgets, and CMake.

## Development setup

Follow [BUILDING.md](BUILDING.md) to install the toolchain and build the
project. Before opening a pull request:

1. Configure and build from a clean build directory.
2. Run the application to confirm it starts.
3. Run the test suite (`ctest --preset windows-msvc-debug`, or see
   [docs/development/UNIT_TESTING.md](docs/development/UNIT_TESTING.md)).
4. Add or update tests for behavior you change.
5. Make sure no build output, IDE state, or generated files are staged.

## Coding guidelines

Follow [CODING_STANDARDS.md](CODING_STANDARDS.md) for the full conventions.

- Write standard C++20. Compiler-specific language extensions are disabled.
- Match the style of the surrounding code; avoid drive-by reformatting.
- Keep modules separated along the boundaries described in
  [docs/architecture/overview.md](docs/architecture/overview.md) and
  [docs/architecture/PROJECT_STRUCTURE.md](docs/architecture/PROJECT_STRUCTURE.md).
- Prefer the standard library and Qt facilities over new dependencies.
- Respect the formatting rules in `.editorconfig` (UTF-8, LF, four-space
  indentation).
- Keep platform-specific code isolated and guarded, with both Windows and
  Linux kept working.

## Commits

- Make one logical change per commit.
- Use a short imperative subject line, for example
  `Add media decoder interface`.
- Explain non-obvious decisions in the commit body.

## Pull requests

- Describe what changed and why, and how it was tested.
- Update documentation when behavior, structure, or the build changes.
- Note any new dependency, its license, and why it is needed.
- Avoid committing generated files or third-party source code.

## Licensing of contributions

Keymist does not have a project license yet. See [LICENSE](LICENSE). Do not
submit code copied from another project, and do not add dependencies with
licenses that have not been reviewed by the maintainers. Contribution terms
will be confirmed before the project license is finalized.

## Third-party code

- Follow [docs/development/DEPENDENCY_MANAGEMENT.md](docs/development/DEPENDENCY_MANAGEMENT.md)
  when adding a dependency, and record its version, source, and license.
- Update [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) whenever a dependency
  is added, upgraded, removed, or redistributed.
- Do not copy code from HYLO, OpenShot, or any other project.
- Do not add GPL-licensed code or dependencies without an explicit licensing
  review; Keymist is intended for commercial distribution.
- Qt and FFmpeg have their own licensing obligations that must be understood
  before any binary is distributed.
