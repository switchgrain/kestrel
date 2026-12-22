# Phase 0B — minimal desktop host: plan and decisions

Status: in progress. The owner approved this plan on 2026-12-22. Each slice is reviewed and accepted
separately; nothing below is accepted until its slice is.

## Slices, in order

| # | Slice | Outcome |
| --- | --- | --- |
| 1 | Logging | Lines reach the console and a log file, from any thread. Accepted 2026-12-22 |
| 2 | Dependency rehearsal | SDL3 and Dear ImGui build from pinned sources; an empty window opens and closes cleanly |
| 3 | Host and docking | A dockspace with panes that can be dragged and docked; every initialisation failure is checked |
| 4 | Theme and fonts | V1's colours and Geist fonts through FreeType, dark and light |
| 5 | Kestrel's own frame | The borderless window with V1's title bar and a status bar |
| 6 | Shader fixture | One Slang shader compiled and drawn |
| 7 | Headless and evidence | `--headless` starts with no window or GPU; screenshots in both themes; layout restored |

## Decisions the owner made

1. **Logging is Kestrel's own code, in `base`.** No logging library.
2. **SDL3 is built from pinned source, without V1's Direct3D 12 patch.** V1 patched SDL 3.4.18 to read GPU
   timestamps. The owner reports that SDL 3.6 adds timestamp queries itself, at pass boundaries, and that
   3.5.2 is its preview; this has not been checked from this repository. 0B needs no GPU timing, so it
   starts on the stable 3.4.18 that V1 uses and moves to 3.6.0 when that is released, before GPU timing
   is written.
3. **Dear ImGui v1.93.0-docking is vendored in `third_party/imgui`,** the core with the SDL3 and SDL GPU
   backends. The owner recalls much effort in V1 to get the docking behaviour wanted; V1 turned off
   ImGui's own tab bars and drew its own. 0B starts with ImGui's tab bars, and whether to replace them is
   decided when the shell is built out.
4. **FreeType draws the text,** as in V1, pinned at 2.14.3.
5. **Design tokens are generated,** not typed in: a copy of V1's `tokens.json` in `assets/`, and a
   generator that writes the C++ header, which is committed. The generator is expected to grow.
6. **The docking layout is kept in a file in the settings folder** until projects exist. V1 keeps it in
   the project; this is a temporary difference.

## What V1 does, for reference

V1 revision `60d688b3`. Start-up is in `src/app/kestrel/main.odin` (`main` and `run`), the frame loop in
the same file with `present.odin` and `src/shell/pacing.odin`, docking in `src/shell/docks.odin`, the
theme in `src/ui/theme.odin` and `fonts.odin`, headless in `src/app/kestrel/headless.odin`, and logging
in `src/logs`.

## Slice 1, logging: what was accepted

`src/base/log.hpp` states the contract. Measured in the release configuration: 8.5 microseconds for a line
written to the file, which is flushed after every line, and 5.6 nanoseconds for a call dropped by level.

Left open, by agreement:

- The executable logs to the console only. It opens a log file once there is a settings folder, which
  comes with SDL in slice 2. That folder must not be V1's.
- Nothing tests what reaches the console, a write that fails, or two fallback file names chosen in the
  same millisecond.
- The thread test shows that lines arrive whole and in each thread's order. It passes with the lock
  removed, so it does not show that the lock is needed.
- Fallback log files, `kestrel.<UTC time>.log`, are never cleaned up.

Round 1 of the review ran on Opus 5.6. Round 2 was Codex with `gpt-6.3-astra`; it could not run the tests
in its sandbox, so its findings came from reading the code, and each was checked against the code.
