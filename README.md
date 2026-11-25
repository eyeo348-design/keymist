# Keymist

Keymist is an independent, cross-platform video editor for Windows and Linux.

> **Status: pre-alpha (0.1.0 foundation).** This repository currently contains
> project scaffolding and a minimal application entry point only. There is no
> editing, playback, timeline, effects, or rendering functionality yet.

## Requirements

| Component | Requirement |
| --- | --- |
| CMake | 3.21 or newer |
| C++ compiler | C++20 support (MSVC 2022, GCC 11+, or Clang 14+) |
| Qt | Qt 6.5 or newer, Widgets module (6.8 LTS recommended) |
| FFmpeg | Planned; not integrated in 0.1.0 |

Ninja is optional but recommended for fast local builds on both platforms.

## Building

The build uses out-of-source directories; `build/` is excluded from version
control.

### Windows

Run the commands from a Visual Studio 2022 developer prompt (or any shell
where the MSVC environment is initialized):

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug `
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build
.\build\bin\keymist.exe
```

Replace the Qt path with the kit installed on your machine. Without `-G Ninja`,
CMake selects the default Visual Studio generator and `--config` selects the
configuration at build time.

### Linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
./build/bin/keymist
```

Qt is normally found through the system package manager. For a Qt installation
outside the default search path, add `-DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64`.

See [docs/development/building.md](docs/development/building.md) for prerequisites,
configuration options, and troubleshooting.

## Repository layout

```text
.
├── CMakeLists.txt          Root build definition (C++20, Qt 6 Widgets)
├── src/
│   ├── app/                Minimal application entry point (the only target)
│   ├── core/               Planned: shared foundations
│   ├── media/              Planned: media and FFmpeg integration
│   ├── timeline/           Planned: timeline model
│   ├── effects/            Planned: effects engine
│   ├── audio/              Planned: audio processing
│   ├── project/            Planned: project persistence
│   └── ui/                 Planned: editor user interface
├── resources/              Icons, fonts, and themes (placeholders)
├── tests/                  C++20 environment check
├── tools/                  Development tooling (placeholder)
└── docs/                   Architecture, development, and decision records
```

Directories marked as planned are organizational placeholders. They contain no
implementation and are not part of the build yet.

## Documentation

- [Architecture overview](docs/architecture/overview.md)
- [Building from source](docs/development/building.md)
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
