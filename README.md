# Kestrel V2

A native application for subsurface and reservoir engineering, written in C++23. It is a deliberate
reimplementation of the Odin application (V1), which stays untouched as the reference.

Start with [AGENTS.md](AGENTS.md), then the four documents in [docs/](docs/).

## What you need

- Windows x64.
- Visual Studio 2026 or its Build Tools, with the "Desktop development with C++" workload: MSVC
  toolset 14.52, Windows SDK 10.0.26100.0, and the bundled CMake, Ninja, clang-format and clang-tidy.
- Git, on `PATH`. The `format`, `format:check` and `tidy` tasks ask it for the list of source files.
- Optional: [Task](https://taskfile.dev) on `PATH`, for the short commands below.

The Visual Studio tools need no `PATH` set-up. `tools\with-msvc.cmd` finds Visual Studio and runs one
command inside its x64 build environment.

## Commands

| With Task | Without Task | Does |
| --- | --- | --- |
| `task configure` | `tools\with-msvc.cmd cmake --preset debug` | Checks the toolchain and generates `build/debug` |
| `task build` | `tools\with-msvc.cmd cmake --build --preset debug` | Compiles what changed |
| `task test` | `tools\with-msvc.cmd ctest --preset debug` | Runs every test |
| `task run` | `tools\with-msvc.cmd build\debug\kestrel.exe` | Runs Kestrel |
| `task format` | | Formats first-party C++ with clang-format |
| `task format:check` | | Fails if a file is not formatted |
| `task tidy` | | Runs clang-tidy with the checks in `.clang-tidy` |
| `task clean` | `rmdir /s /q build` | Deletes all generated output |

`build`, `test`, `run` and `tidy` first do the steps before them: `task test` configures if `build/debug`
does not exist, builds, then tests. The commands in the middle column each do one step only, so by hand
the order is configure, build, test.

`configure`, `build`, `test`, `run` and `tidy` take a preset: `task test PRESET=release`. `format` and
`format:check` work on the source files, and `clean` deletes every preset's output.

After changing `CMakePresets.json` or `tools\with-msvc.cmd`, or updating Visual Studio, run `task clean`
and build again. Nothing detects those changes.

| Preset | Build | For |
| --- | --- | --- |
| `debug` | No optimization, MSVC run-time checks | Daily work |
| `release` | Optimized, with debug information | Measuring, and what a user will run |
| `asan` | Debug with AddressSanitizer | Finding memory errors |

## Layout

| Path | Holds |
| --- | --- |
| `CMakeLists.txt` | The whole first-party build: three targets and two tests |
| `CLAUDE.md` | What Claude Code does in addition to `AGENTS.md`: the two reviews before a pull request |
| `CMakePresets.json` | The three presets above |
| `cmake/` | The toolchain pin, the first-party compiler options, and the toolchain checks with their probe programs |
| `src/base/` | Number types, the `Result` error convention, checked arithmetic |
| `src/app/` | The executable's `main` |
| `tests/` | One folder per module under `src/`, and `support/` for the test harness |
| `tools/` | `with-msvc.cmd`, the build-environment wrapper |
| `docs/` | Policy documents, and `notes/` for records such as the bootstrap report |
| `build/` | Generated output, one folder per preset. Not in Git |
