# Keymist

Keymist is an independent, cross-platform video editor for Windows and Linux.

> **Status: pre-alpha (0.1.0 foundation).** This repository currently contains
> project scaffolding, the core logging and error-handling foundations, the
> in-memory project and media models, JSON project save/load, and a minimal
> application with an explicit lifecycle. There is no editing, playback, timeline
> UI, effects, or rendering functionality yet.

## Requirements

| Component | Requirement |
| --- | --- |
| CMake | 3.21 or newer |
| C++ compiler | C++20 support (MSVC 2022, GCC 11+, or Clang 14+) |
| Qt | Qt 6.5 or newer, Widgets module (6.8 LTS recommended) |
| FFmpeg | Planned; not integrated in 0.1.0 |

Ninja is optional but recommended for fast local builds on both platforms.

## Building

The build uses out-of-source directories under `build/`, one per preset;
`build/` is excluded from version control. Qt is not hardcoded anywhere: point
`CMAKE_PREFIX_PATH` at your Qt kit before configuring.

### Windows

Run the commands from a Visual Studio 2022 developer prompt:

```powershell
$env:CMAKE_PREFIX_PATH = "C:/Qt/6.8.3/msvc2022_64"
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
.\build\windows-msvc-debug\bin\Debug\keymist.exe
```

### Linux

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
./build/linux-gcc-debug/bin/keymist
```

Release uses the matching `-release` presets, and tests run with
`ctest --preset <name>`. See [docs/development/CMAKE_SETUP.md](docs/development/CMAKE_SETUP.md)
for the full preset list, build options, and troubleshooting,
[docs/development/UNIT_TESTING.md](docs/development/UNIT_TESTING.md) for the
GoogleTest suite, or [docs/development/building.md](docs/development/building.md)
for prerequisites. The directory responsibilities and dependency rules are in
[docs/architecture/PROJECT_STRUCTURE.md](docs/architecture/PROJECT_STRUCTURE.md).

Continuous integration runs the same presets on Windows and Linux for every push
and pull request; see
[docs/development/GITHUB_ACTIONS.md](docs/development/GITHUB_ACTIONS.md).

## Repository layout

```text
.
├── CMakeLists.txt          Root build definition (C++20, options, subdirectories)
├── CMakePresets.json       Configure, build, and test presets
├── cmake/                  Compiler, platform, and dependency modules
├── src/
│   ├── app/                Entry point and application lifecycle
│   ├── ui/                 Qt 6 Widgets (keymist_ui)
│   ├── core/               Shared foundations (keymist_core): logging, errors
│   ├── media/              Media metadata model and probing (keymist_media, Qt-free)
│   ├── project/            Project data model (keymist_project, Qt-free)
│   ├── project_io/         JSON project format and safe save/load (Qt-free)
│   ├── timeline/           Planned: timeline model and editing
│   ├── audio/              Planned: audio processing
│   └── effects/            Planned: effects
├── resources/              Icons, images, fonts, themes, translations, qrc
├── tests/                  Toolchain check and GoogleTest module suites
├── tools/development/      Development-only tooling
├── .github/workflows/      GitHub Actions CI (ci.yml)
└── docs/                   Architecture, development, decisions, user docs
```

Directories marked as planned are reserved module boundaries. They contain no
implementation and are not part of the build yet; their `include/` and `src/`
layouts are created with the first real code.

## Documentation

- [Building Keymist](BUILDING.md) — configure, build, test, and troubleshoot on Windows and Linux
- [Coding standards](CODING_STANDARDS.md) — naming, formatting, ownership, errors, logging, Qt, and testing conventions
- [Architecture overview](docs/architecture/overview.md)
- [Project structure](docs/architecture/PROJECT_STRUCTURE.md)
- [Project serialization](docs/architecture/PROJECT_SERIALIZATION.md)
- [Logging system](docs/architecture/LOGGING_SYSTEM.md)
- [Error handling](docs/architecture/ERROR_HANDLING.md)
- [Application lifecycle](docs/architecture/APPLICATION_LIFECYCLE.md)
- [Application configuration](docs/architecture/APPLICATION_CONFIGURATION.md)
- [Building from source](docs/development/building.md)
- [Debug and Release configurations](docs/development/BUILD_CONFIGURATIONS.md)
- [CMake build system](docs/development/CMAKE_SETUP.md)
- [MSVC Windows setup](docs/development/MSVC_WINDOWS_SETUP.md)
- [Linux toolchain setup](docs/development/LINUX_TOOLCHAIN_SETUP.md)
- [Qt 6 Widgets setup](docs/development/QT6_SETUP.md)
- [C++20 setup and verification](docs/development/CPP20_SETUP.md)
- [Architecture decision records](docs/decisions/README.md)

## Contributing

Contribution guidelines are in [CONTRIBUTING.md](CONTRIBUTING.md).

## License

**No license has been selected for Keymist yet.** [LICENSE](LICENSE) is a
placeholder that reserves all rights; it is not an open-source license. Do not
assume the project may be used, modified, or redistributed until a license is
chosen and published.

Qt is a third-party dependency and remains governed by its own license terms.
Third-party components, their copyright notices, and their license texts are
listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
