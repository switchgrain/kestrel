# Phase 0B — minimal desktop host: plan and decisions

Status: in progress. The owner approved this plan on 2026-12-22. Each slice is reviewed and accepted
separately; nothing below is accepted until its slice is.

## Slices, in order

| # | Slice | Outcome |
| --- | --- | --- |
| 1 | Logging | Lines reach the console and a log file, from any thread. Accepted 2026-12-22 |
| 2 | Dependency rehearsal | SDL3 and Dear ImGui build from pinned sources; an empty window opens and closes cleanly. Accepted 2026-12-22 |
| 3a | GPU device and Dear ImGui | Dear ImGui is drawn into the window through SDL GPU; every initialisation failure is checked. Accepted 2026-12-22 |
| 3b | Docking | A dockspace with panes that can be dragged and docked. Accepted 2026-12-22 |
| 4a | Design tokens | Every token generated from the design system's file and applied as the theme, dark and light. Accepted 2026-12-22 |
| 4b | Fonts | The Geist and Noto fonts through FreeType, sized as V1 sizes them. Accepted 2026-12-22 |
| 4c | Switching and scale | The theme switched while running; the style rebuilt when the display's scale changes. Accepted 2026-12-22 |
| 5a | Icons | The design system's 182 icons, cut into lines when building and drawn by Kestrel. Accepted 2026-12-22 |
| 5b | Kestrel's own frame | The borderless window with V1's title bar, its buttons present but mostly idle, and a placeholder status bar. Accepted 2026-12-22 |
| 5c | Drawing while resizing | The window redraws as its edge is dragged. Accepted 2026-12-22 |
| 6 | Shader fixture | One Slang shader compiled when building for Direct3D 12 and Vulkan, and drawn as a triangle. Accepted 2026-12-22 |
| 7 | Headless and evidence | `--headless` starts with no window or GPU; pictures in both themes; the layout and the theme remembered between runs. Accepted 2026-12-22 |

## Decisions the owner made

1. **Logging is Kestrel's own code, in `base`.** No logging library.
2. **SDL3 is built from pinned source, without V1's Direct3D 12 patch.** V1 patched SDL 3.4.18 to read GPU
   timestamps. The owner reports that SDL 3.6 adds timestamp queries itself, at pass boundaries, and that
   3.5.2 is its preview; this has not been checked from this repository. 0B needs no GPU timing, so it
   starts on the stable 3.4.18 that V1 uses and moves to 3.6.0 when that is released, before GPU timing
   is written.
3. **Dear ImGui v1.93.0-docking is vendored in `third_party/imgui`,** the core with the SDL3 and SDL GPU
   backends. Phase 0B uses its docking as it is, with its own tab bars.
8. **Kestrel will have a docking system of its own, built when the shell is** (2026-12-22). V1 wrote
   about 1,700 lines on top of Dear ImGui's 4,000-line docking, mostly to work round having turned its
   tab bars off in order to draw Kestrel's own headers and tabs, and reads Dear ImGui's private
   `DockNode` in 14 places. Our own is expected to be a similar amount of plain code and a day or two
   to build and tune, with the layout as a small tree of structs that can be tested without a window,
   saved as we choose and driven by scripts. The behaviour the owner tuned V1 against, and the
   reference for its feel, is DevExpress's DockManager for WPF. It starts as a pilot on a few panes that
   the owner tries by hand.
4. **FreeType draws the text,** as in V1, pinned at 2.14.3.
5. **Design tokens are generated,** not typed in: a copy of V1's `tokens.json` in `assets/`, and a
   generator that writes the C++ header, which is committed. The generator is expected to grow.
6. **The docking layout is kept in a file in the settings folder** until projects exist. V1 keeps it in
   the project; this is a temporary difference.

7. **The code is plain C++, closer to C and Odin than to idiomatic modern C++** (2026-12-22). The first
   two slices were written with move-only owner classes, a custom deleter and a compile-time template in
   the log. The owner could not read them, and understanding the code is the point of the rewrite. The
   rules are in "Plain C++ first" in `docs/coding-style.md` and the reviewers' priorities in "Reviewing"
   in `AGENTS.md`. The existing code was rewritten to them: cleanup is `KESTREL_DEFER` beside the
   acquisition, the log is called through macros, and the `Video` and `Window` classes are gone.
   Removed with them, knowingly: handling of a formatter that throws, of a folder named `kestrel.log`,
   and of two fallback log names chosen in the same millisecond.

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

## Slice 2, dependency rehearsal: what was accepted

The owner accepted slice 2, the plain C++ rewrite of slices 1 and 2, and the cleanup after an independent
review, on 2026-12-22.

Left open, by agreement:

- Nothing was run on a display scaled above 100 %, so the window's scaling and fitting were only read.
- No automated test closes the window by hand, or makes video or window creation fail.
- The event loop wakes every 100 ms when idle. Slice 3 replaces it with V1's pacing.
- Kestrel needs Windows 10 version 1903 or later, for the UTF-8 manifest.
- The plain C++ rewrite was reviewed independently for the owner and not through the two review rounds.

## Slice 3a, GPU device and Dear ImGui: what was accepted

Slice 3 was split in two at the owner's choice. 3a starts the GPU device and Dear ImGui and draws one
small window each frame; on the development machine SDL picks its Direct3D 12 backend.

Left open, by agreement:

- Vulkan was run for three turns with exit code 0 by both reviewers; its window was not looked at.
- The display's scale is read once at start-up. A window moved to a display of another scale keeps it.
- While the window is being resized the last picture is stretched. V1 draws from inside Windows' resize
  loop; that is a later slice.
- The loop draws one frame every 100 ms when idle, and three without waiting after any input.
- A debug build logs two harmless SDL warnings at start-up, about `WinPixEventRuntime.dll` and a
  Direct3D feature check.
- The picture of the window used as evidence was taken with a script kept under `build/`.

Round 1 of the review ran on Opus 5.6 and found nothing Required. Round 2, Codex, found one Required
defect, a discarded result of the GPU wait at shutdown, which was fixed.

## Slice 3b, docking: what was accepted

The owner accepted slice 3b on 2026-12-22 after trying the window by hand: dragging, docking and resizing
panes work.

Left open, by agreement:

- The layout is rebuilt on every start, until slice 7.
- On a small display at a very high scale the two side docks leave little room for documents, as in V1.

Round 1 of the review ran on Opus 5.6 and found nothing Required; it removed three guards that protected
nothing. Round 2, Codex, found nothing Required in the C++ and one Required fault in the capture script,
which was fixed.

## Slice 4a, design tokens: what was accepted

The owner accepted slice 4a on 2026-12-22. At his choice the generator covers the whole token file in
one go, including the shadows, easing curves and z-order that came from the design system's CSS and that
nothing uses yet.

Left open, by agreement:

- The document area is drawn in the panel colour; V1 draws documents on the lighter viewport colour.
  That waits for Kestrel's own pane headers.
- The generator does not reject duplicate keys inside the JSON file, or a font name containing a comma.
- No automated test shows that `--theme` reaches the window; both themes were looked at in pictures.

Round 1 of the review ran on Opus 5.6 and found one Required fault, a generated comment that gave the
order of a shadow's layers backwards. Round 2, Codex, accepted the C++ and found no wrong value; it held
the generator on five kinds of malformed input, all of which it now refuses.

## Slice 4b, fonts: what was accepted

The owner accepted slice 4b on 2026-12-22. Fonts are embedded by a Python generator the build runs,
chosen over Dear ImGui's `binary_to_compressed_c` and a CMake-only embed because it can also read each
font's line height in ems, which removes V1's font parser from the running program.

Left open, by agreement:

- FreeType's pinned checksum is of what SourceForge served; Savannah could not be reached to compare.
- A Kestrel given to anyone must carry the three font licence files and credit the FreeType Team.
  Nothing packages them yet; that belongs to the release work.
- FreeType is built whole. V1 builds only the modules a TrueType font needs.
- A clean build of one preset takes about 80 seconds, up from about 40.
- Letter spacing from the text styles is not applied.
- No test would catch two faces swapped in the table; the sample of text styles in the window shows it.

Round 1 of the review ran on Opus 5.6 and found one Required fault: `task tidy` failed on a fresh
checkout. Round 2, Codex, accepted the C++ unchanged and found two Required faults in the build inputs:
the font parser ignored a table's declared length, and a deleted font left an incremental build using
its old embedded copy. All three were fixed.

## Slice 4c, switching and scale: what was accepted

The owner accepted slice 4c on 2026-12-22. It closes the gap left open in slice 3a, where the display's
scale was read once at start-up.

Left open, by agreement:

- The theme is not remembered between runs. That needs a settings file, which comes with slice 7.
- The Dark and Light buttons in the document pane stand in for the title bar's theme button, slice 5.
- The docks keep their pixel sizes when the scale changes.
- No automated test covers switching or the scale change. Both were checked by temporary edits and by a
  synthetic click through SDL's event queue.
- A real change of display scale has not been tried: neither moving the window between displays nor
  changing Windows' scaling while Kestrel runs.

Round 1 of the review ran on Opus 5.6. Neither round found anything Required.

## Slice 5a, icons: what was accepted

The owner accepted slice 5a on 2026-12-22. Curves are cut into straight pieces because a GPU draws
straight edges; V1 does that when it starts, and V2 does it when building, so that the running program
has no SVG reader. All 182 icons are generated, at the owner's choice, though the title bar needs six.

Left open, by agreement:

- Nothing was run on a display scaled above 100 %. The rule that picks the line width from the icon's
  logical size rests on arithmetic and on V1's code.
- The generator accepts doubled or trailing commas in a path and an arc flag written `1.0`; they read as
  what they mean. It does not detect a filled shape that crosses itself or has a hole; no icon has one.
- The sheet of icons in the document pane is cut off at the larger size. It is a placeholder.
- One capture of the window with `task shot` failed and worked when repeated; the cause is not known.

Round 1 of the review ran on Opus 5.6 and found one Required fault: the line width was chosen from the
size in real pixels. Round 2, Codex, accepted the C++, the build and all 182 icons, and held the
generator on inputs it had not met; the ones that could draw a wrong picture are now refused or corrected.

## Slice 5b, Kestrel's own frame: what was accepted

The owner accepted slice 5b on 2026-12-22. Every button of V1's title bar is shown, at the owner's
choice; theme, minimise, maximise or restore, and close work, and the rest are idle. The unit systems
show SI as chosen and a click changes nothing, so that the bar does not suggest units that Kestrel does
not have yet.

The owner found that Win+Arrow did not snap the window as it does others. Dear ImGui's SDL backend
sets SDL's `SDL_BORDERLESS_WINDOWED_STYLE` to off for windows of its own; SDL applied that to Kestrel's
window the first time it was restored, and it lost its caption style. `run.cpp` sets it back on after the
backend has started. The owner tried Win+Arrow again by hand and it works. An upgrade of Dear ImGui or
SDL should be followed by the same try.

Left open, by agreement:

- A pane floated over the title bar cannot be grabbed by its title there: pressing it drags the whole
  window. The pane still moves by its body. This belongs to Kestrel's own docking system.
- The maximised size may be wrong on a second display larger than the primary one. Both displays here
  are the same size, so it was not tried. V1 has the same arithmetic.
- A taskbar set to hide itself may not slide out over a maximised Kestrel. Not tried.
- The window's last picture stretches while an edge is dragged. That is slice 5c.
- The logo's generator does not check for a transform on the bird or an outline with no area; the logo
  is one fixed file.
- No test covers the buttons' registration for the hit test, the carrying out of what they ask for, or
  the maximised size. Those were checked by running Kestrel and by the owner's hand.

Round 1 of the review ran on Opus 5.6 and found nothing Required; its recommendations gave the window a
smallest size, took the Windows subclass off when the window is destroyed, and logged a refused minimise
or maximise. Round 2, Codex, held the slice on two findings: the smallest size did not follow a change
of the display's scale, which is fixed, and the logo's ground was drawn with arithmetic that another
logo could break, which is now the tile drawn again and clipped.

## Slice 5c, drawing while resizing: what was accepted

The owner accepted slice 5c on 2026-12-22, after dragging the window's edges by hand and finding the
redraw smooth. A function registered with SDL draws a frame when the window's size changes; it answers
SDL's change of size only, and not the exposures V1 also answered.

Left open, by agreement:

- These frames wait for a free picture like any other. V1 drew them without waiting so that the drag
  was not held back. The owner saw no stutter, so the second way of drawing a frame was not added.
- A window dragged onto a display of another scale while it is being resized keeps the old style until
  the button is let go. V1 did the same.
- The count of these frames in the log includes one for which SDL had no picture.
- No automated test covers the function. It was run by resizing the window through Windows' own calls,
  on Direct3D 12 and, for the first time on screen, on Vulkan.

Round 1 of the review ran on Opus 5.6, removed a flag carried over from V1 that protected nothing here,
and found nothing Required. Round 2, Codex, ran beside round 1 and not after it, on the file as round 1
left it. It held the slice on one finding: a frame that failed after the loop's last look, when
maximising for instance, ended as a successful run. The loop now reports it when it ends.

## Slice 6, shader fixture: what was accepted

The owner accepted slice 6 on 2026-12-22. One Slang shader, `src/app/shader_fixture.slang`, is compiled
when building into SPIR-V for Vulkan and DXIL for Direct3D 12 and built into the executable as C++
data. It is drawn as a triangle in the "3D window" pane, the same way up and the same colour on both
backends.

- The Slang compiler, 2026.21, is downloaded once as a pinned and checked archive into `.downloads`. It
  is a build tool and is not linked. Its files are the same as the ones V1 used.
- DXC comes from the Windows SDK that the build already uses.
- `tools/shaders/generate.py` runs the compiler and reads its reflection for the number of uniform
  buffers each entry point uses. It refuses what SDL's rules for shader resources forbid, so that such
  a shader fails the build and not a debug run.
- The triangle is drawn after Dear ImGui's drawing, in the same pass, because Dear ImGui's SDL GPU
  backend gives a draw callback the device and not the pass.

Left open, by agreement:

- **The Vulkan form asks for more than SDL's default Vulkan device promises.** Slang writes SPIR-V 1.5,
  and its vertex number needs the draw parameters capability. SDL creates a Vulkan 1.0 device, which
  strictly takes SPIR-V 1.0 without that capability. It works on the owner's machine because the driver
  accepts it; a stricter driver may not, and Vulkan's validation layers, which are not installed here,
  would report it. V1 had the same gap. The owner accepted it for now. It is to be settled when the 3D
  view's shaders arrive, most likely by asking SDL for a newer Vulkan with draw parameters, which keeps
  one shader source and Slang's main path. The other way, compiling through GLSL to SPIR-V 1.0, needs a
  difference for each backend in every vertex shader.
- **The generated files will not suit tens of shaders.** Every entry point of every shader goes into one
  `shader_data.cpp` and `shader_data.hpp` in `kestrel::app`, written by one build command. One changed
  shader then compiles them all again, a new shader rebuilds everything that includes the header, and
  the 3D view's shaders would sit in the application's namespace. Each constant is named after its
  entry point alone, so two files cannot both have a function of the same name. When real shaders
  arrive: one pair of files for each `.slang` file, with its own build command, in its owner's
  namespace.
- The triangle sits on top of a pane floated over it, and is not drawn while its square is partly out
  of view.
- An unpacking of the compiler that was interrupted is repaired by deleting `.downloads/slang-2026.21`.
- A Direct3D 12 device without shader model 6.0 would fail with an error that does not name the cause.
- Not checked: displays scaled above 100 %, and Vulkan's validation layers.

Round 1 of the review ran on Opus 5.6. It removed a parameter with one caller and compiler flags for
resources the generator refuses. It held the slice on one finding, a viewport that could reach past
the window's edge and stop a debug build; the triangle is now drawn only when its square is wholly in
view. The reviewer's own reproduction was not run again against the fix. Round 2, Codex, ran after
round 1 and held the slice on three findings: a triangle marked in a frame with no picture was drawn
in the next at old coordinates, the generator accepted more than SDL's four uniform buffers, and the
Vulkan gap above. The first two are fixed; the third is the owner's decision recorded here.

## Slice 7, headless and evidence: what was accepted

The owner accepted slice 7 on 2026-12-22. It was built on `main`, at the owner's choice, and not on a
branch.

- `--headless` is a flag with no value. Kestrel opens its log, logs the versions, says that there is
  nothing to run yet and exits with 0 before SDL's video or the GPU is started. Nothing can drive it
  until the document and automation exist.
- The theme is kept in `settings.txt` in the settings folder as `theme = light`, in plain
  `name = value` lines read by Kestrel's own code. `--theme` wins for that run, and the theme in use at
  a clean exit is the one saved. JSON, and with it a parser, waits for the project's format.
- The layout is Dear ImGui's own text in `layout.ini`, which Kestrel reads before the first frame and
  writes when Dear ImGui reports a change and at a clean exit. The file goes when Kestrel has docking of
  its own.
- A settings file that is missing is not a fault and causes no warning; the log says which theme is in
  use. One that cannot be read causes a warning. The proposal had said a warning for both.
- Pictures stay with `tools/capture-window.ps1`, which now removes its own `layout.ini` first so that a
  picture shows the default layout. Both themes were pictured and looked at.

Left open, by agreement:

- **Dock sizes are remembered in pixels, but the window always opens at 1280 by 800.** A dock widened
  in a maximised window squeezes the document area at the next start: a right dock of 1000 pixels left
  the 3D window 32 pixels wide. Remembering the window's size and place, which was left out of this
  slice, is the fix. Deleting `layout.ini` recovers.
- A layout saved at one display scale is loaded unchanged at another.
- A settings file that another program holds open at start is read as absent, and overwritten with the
  defaults at exit.
- A theme switch is lost if Kestrel later stops badly; a change of layout is kept.
- Two Kestrels that close at the same instant write through one temporary file, and one save can fail
  or be mixed with the other.
- No size limit is put on the two files.
- The test of restoring runs the default arrangement twice. That a changed arrangement comes back was
  shown once by hand, by starting Kestrel on an altered `layout.ini` and looking at the picture. A
  seeded layout in a test would depend on the size of the display.
- The settings tests of two presets run at the same moment share one temporary folder.
- Not tried by the agent: switching the theme by its button, dragging panes, and the save a few seconds
  after a pane is moved.

Round 1 of the review ran on Opus 5.6. It made the event loop hold the theme in one place and removed a
return value nobody read. It held the slice on one finding: the window test failed on its second run in
a build folder, because a clean exit now leaves a layout behind; the test now starts from an empty
folder. It also showed that the check for a failed read could not fire, which is corrected. Round 2,
Codex, ran after round 1 and held the slice on four findings. One is fixed: a layout with every pane
floating was replaced by the default one, because Dear ImGui does not keep an empty dock space. The
missing warning, the size limit and the shared temporary file are recorded above with the reasons.
Of its recommendations, the settings are now saved after the last check of the GPU and not before.
