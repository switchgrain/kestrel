# Kestrel V2

A native application for subsurface and reservoir engineering, written in C++23. It is a deliberate
reimplementation of the Odin application (V1), which stays untouched as the reference.

Start with [AGENTS.md](AGENTS.md), then the four documents in [docs/](docs/).

## What you need

- Windows 10 version 1903 or later, x64. Kestrel's manifest makes its code page UTF-8, which older
  versions of Windows ignore.
- Visual Studio 2026 or its Build Tools, with the "Desktop development with C++" workload: MSVC
  toolset 14.52, Windows SDK 10.0.26100.0, and the bundled CMake, Ninja, clang-format and clang-tidy.
- An internet connection the first time a preset is configured: the SDL3 and FreeType
  source archives and the Slang shader compiler (64 MB, 182 MB unpacked) are downloaded into
  `.downloads/`, checked against recorded SHA-256 values, and kept there for later builds.
- Python 3.10 or later on `PATH`, standard library only: for the generators under `tools/` and the tests that
  check their output. Configuring looks for it.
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
| `task tokens` | `python tools/tokens/generate.py` | Writes `src/ui/tokens.hpp` from the design system's tokens |
| `task shot` | | Saves a picture of Kestrel's window to `build/shots/kestrel-dark.png`; `THEME=light` for the other |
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
| `CMakeLists.txt` | The whole first-party build: its libraries, the executable and the tests |
| `CLAUDE.md` | What Claude Code does in addition to `AGENTS.md`: the two reviews before a pull request |
| `CMakePresets.json` | The three presets above |
| `cmake/` | The toolchain pin, the first-party compiler options, the toolchain checks with their probe programs, and `dependencies.cmake`, the record of every dependency |
| `third_party/` | Vendored code, exactly as upstream published it |
| `src/base/` | Number types, the `Result` error convention, checked arithmetic, the log |
| `src/platform/` | What Kestrel asks of the operating system: the settings folder through SDL3, and in `frame_windows.cpp`, the one Windows-only file, maximising without covering the taskbar |
| `src/ui/` | The design system as Dear ImGui sees it: the generated tokens and the theme |
| `assets/design/` | The design system's own files, copied in: `tokens.json`, the 182 icons and the logo |
| `assets/fonts/` | Geist, Geist Mono and the Noto fallbacks, with their licences. The build writes the fonts, not the licences, into the program |
| `src/app/` | The command line, start-up and the event loop, what is remembered between runs, the executable's `main`, and `shader_fixture.slang`, the one shader so far |
| `tests/` | A folder for each module under `src/` that has tests, and `support/` for the test harness |
| `tools/` | `with-msvc.cmd`, the build-environment wrapper, `capture-window.ps1`, which pictures the window, `tokens/`, the design-token generator, and `fonts/`, `icons/` and `shaders/`, which write the fonts, the icons and the compiled shaders as C++ data during the build |
| `docs/` | Policy documents, and `notes/` for records such as the bootstrap report |
| `build/` | Generated output, one folder per preset. Not in Git |
| `.downloads/` | Archives of downloaded dependencies, and the Slang compiler unpacked. Not in Git |

## Running Kestrel

`task run` opens the window. The log goes to the console and to `kestrel.log` in the settings folder,
`%APPDATA%\Kestrel V2`. If that file is in use by another Kestrel, this one writes to
`kestrel.<UTC time>.log` beside it; if no file can be created, it runs with the console only and
remembers nothing.

Kestrel keeps two more files in that folder, and reads them at the next start: `settings.txt`, which
holds the theme, and `layout.ini`, which holds where the panes are docked. Delete `layout.ini` to get
the default layout back.

| Argument | Does |
| --- | --- |
| `--log-level LEVEL` | `debug`, `info`, `warning` or `error`; `info` if absent |
| `--theme THEME` | `dark` or `light`; the theme of the last run if absent, and `dark` the first time |
| `--settings-folder PATH` | Uses `PATH` for the settings and the log |
| `--frames N` | Exits after `N` turns of the event loop, from 1 to 1000000, or sooner if the window is closed; for tests |
| `--headless` | Starts with no window and no GPU. Nothing can drive Kestrel that way yet, so it logs that and exits |

Kestrel exits with 0 on success, 1 when something it needed could not be started, and 2 when the command
line is refused.
