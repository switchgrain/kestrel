# Phase 0A — bootstrap report

Status: accepted by the owner on 2026-12-22, with these decisions:

- Indentation is four spaces. The bootstrap was first written with tabs.
- The `base` types, the `Result` convention and Task as the entry point are approved.
- The small test harness stays until the tests need more; a test framework is chosen then.
- Logging is to be designed properly and early, before code depends on ad hoc output.

## The toolchain, as found on the development machine

| Tool | Version | Where it comes from |
| --- | --- | --- |
| Visual Studio | Enterprise 2026, 18.12.12405.243 | Installed |
| MSVC toolset | 14.52.37025; `cl.exe` reports 19.52.37029 | Visual Studio |
| Windows SDK | 10.0.26100.0 (10.0.22621.0 and 10.0.17763.0 are also installed) | Visual Studio |
| CMake | 4.3.1-msvc1 | Bundled with Visual Studio |
| Ninja | 1.13.2 | Bundled with Visual Studio |
| clang-format, clang-tidy | 22.1.3 | Bundled with Visual Studio |
| clang-cl | not installed | |
| Task | 3.50.0 | Installed through winget; optional |
| Git | 2.45.1.windows.1 | |

None of the Visual Studio tools is on `PATH`. `tools/with-msvc.cmd` locates Visual Studio with
`vswhere.exe` and runs a command inside `vcvars64.bat` for toolset 14.52 and SDK 10.0.26100.0.

**Pin:** MSVC 19.52.x for x64 and Windows SDK 10.0.26100.0, enforced by `cmake/toolchain_pin.cmake`
at configure time. CMake, Ninja and the LLVM tools are whatever that Visual Studio installation bundles;
they are recorded above but not enforced. The owner accepted this narrower pin on 2026-12-22 while
Kestrel is developed on one machine; it is to be hardened when a second machine or a toolchain upgrade
comes.

## C++23 facilities verified

Each is a small program in `cmake/probes/`, compiled and linked with the first-party language and
warning options on every configure. The probes are not built with AddressSanitizer in the `asan` preset.

| Check | Result |
| --- | --- |
| `__cplusplus == 202302L`, as a `static_assert` | Compiles |
| `std::expected`, with a struct error and `and_then` | Compiles |
| `std::span`, read-only view and `subspan` | Compiles |
| `std::println` from `<print>` | Compiles |
| Discarding a `[[nodiscard]]` result | Rejected: warning C4834 and error C2220 under `/WX`; the check requires both |

Two things behaved differently from what the tools' documentation suggests:

- CMake 4.3.1 turns `CXX_STANDARD 23` into `/std:c++latest` for this compiler. That mode reports
  `__cplusplus` 202400 and enables features of the next standard. The build passes `/std:c++23` itself.
- clang-tidy 22 does not recognise `/std:c++23`. `task tidy` repeats the mode as `/clang:-std=c++23`.

## Results

Run on 2026-12-22 on a 16-logical-core machine, after deleting each preset's output folder.

| Preset | Configure | Build | Tests |
| --- | --- | --- | --- |
| `debug` | Passed | Passed, no warnings | 2 of 2 passed |
| `release` | Passed | Passed, no warnings | 2 of 2 passed |
| `asan` | Passed | Passed, no warnings | 2 of 2 passed |

`task format:check` and `task tidy` pass on all first-party files.

Checked by deliberately breaking something, in a scratch folder outside the source tree:

- A failing `KESTREL_CHECK` prints the file, line and expression, and the test exits with 1.
- AddressSanitizer reports a heap-buffer-overflow in a program that reads past the end of a
  `std::vector`'s storage through a pointer.
- clang-tidy reports a wrongly cased type and field, a narrowing conversion, a use after move and an
  unnecessary copy of a parameter.

### Build-time baseline (debug preset)

Every command pays about 1.5 s to set up the Visual Studio environment; it is included below.

| Step | Wall time |
| --- | --- |
| Environment set-up alone | 1.5 s |
| Configure from nothing, with the four toolchain checks | 6.2 s |
| Build from nothing (3 source files) | 3.3 s |
| Build with nothing changed | 1.6 s |
| Build after changing `src/base/checked_math.cpp` | 3.0 s |
| Build after touching `src/base/types.hpp` | 3.1 s |
| `ctest -R base` | 1.5 s |

## The V1 reference

- Revision `60d688b3921ed0b37ab6f52525a2a564eacca9ba`, 2026-12-02, "fix(views): pies and bands take
  their clicks, and one card at a time". Checked with `git rev-parse HEAD` in the V1 checkout, which on
  this machine is a sibling folder named `kestrel-v1`.
- Its working tree has one uncommitted change, to `.vscode/settings.json`.
- Compiler: Odin `dev-2026-11` (`odin-version.txt`). Its `AGENTS.md` and `Taskfile.yml` hold the build
  and test instructions. On 2026-12-21 `task test:strict` passed there with 1,136 tests.
- Reusable assets: test models under `tests/data` (psample, norne, doroud, lgr, tutorial-field-2 and
  results, each also as a zip), start-up scripts under `tests/scripts`, design tokens and icons under
  `assets/design`, Slang shaders beside their modules under `src/`, and the Python package under
  `src/python/package`.

Nothing in the V1 checkout was changed.

## Limitations and things not done

- clang-cl is not installed, so the second-compiler check in `docs/coding-style.md` was not run.
- AddressSanitizer instruments the first-party source files, including standard-library code that is
  instantiated from headers into them. Coverage of the precompiled parts of the standard library was not
  established. There is no thread sanitizer on MSVC.
- A program built with the `asan` preset needs a run-time DLL from the Visual Studio environment, so it
  is run through `tools/with-msvc.cmd`, as `task run PRESET=asan` does.
- Changing `CMakePresets.json` or `tools/with-msvc.cmd`, or updating the compiler, is not detected by an
  existing build folder. Run `task clean` first.
- The pin is enforced for the compiler and SDK only.
- The toolset and SDK versions are written in two files, `tools/with-msvc.cmd` and
  `cmake/toolchain_pin.cmake`, because a batch file and CMake share no configuration format.
- No test framework was added. The harness is 30 lines in `tests/support/check.hpp`.
- No continuous integration.

## Independent review

Codex (`gpt-6.3-astra`, high reasoning effort) reviewed the repository read-only on 2026-12-22. It found
`checked_multiply` correct, including against 144,344 cases checked with exact arithmetic, and reported
the findings below. Each was checked against the code and all held.

| Finding | What was done |
| --- | --- |
| `app_smoke` passed even if the program exited with an error, because a CTest output pattern replaces the exit-code check. Reproduced | The pattern is removed; the test checks the exit code |
| `task run PRESET=asan` could not find the sanitizer's run-time DLL. Reproduced | `run` goes through the wrapper |
| The pin accepted any 64-bit target, and its version patterns were loose | It compares the architecture name, the major.minor pair and the SDK version exactly |
| CMake, Ninja and the LLVM tools are not pinned; another LLVM on `PATH` could win | Visual Studio's LLVM folder now goes first on `PATH`. The narrower pin is accepted for now, as above |
| A build folder does not notice a changed preset, wrapper or compiler | Documented here, in the README and in the Taskfile |
| Nothing asserted the C++23 language mode | New probe `cxx23_mode` |
| The negative probe accepted any failure that mentioned C4834 | It requires C2220 as well |
| Two boundary cases were missing from the multiplication tests | Added |
| This note overstated what the probes and AddressSanitizer cover | Narrowed |
| The README overstated "nothing on `PATH`" and blurred which steps a task runs | Corrected |
| A missing `<cstdio>` include; the executable linked `kestrel_base` without using it; the formatter would have included vendored files; Task's version was not recorded | Fixed |

Codex ran the existing debug executables, the formatter, clang-tidy and syntax-only compiles. It did not
run a fresh configure, build or `task test`, because it was told to change nothing.
