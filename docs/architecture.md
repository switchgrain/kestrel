# Kestrel V2 — Architecture

Status: initial architecture, approved direction versus provisional implementation choices are separated below.

## Purpose and scope

Kestrel is a native engineering application, not a GUI around an unrelated simulator. It combines subsurface modeling, large scientific datasets, interactive visualization, automation and numerical capabilities. Future work includes numerical well testing, specialized meshing, flow diagnostics, upscaling and sparse CPU/GPU solvers.

V1 (Odin) proved many product and architecture decisions. Preserve it at a known revision as a buildable reference for behavior, fixtures, design assets and tests. V2 is a separate C++ implementation. The intended UI remains SDL3/SDL GPU, Dear ImGui docking, the established theme, fonts, icons and interaction philosophy, ImPlot where useful, and Slang shaders. The first platform is Windows x64.

We preserve useful workflows and engineering meaning; we do not mechanically preserve internal data structures, bugs or unused machinery. The working assumption is no mandatory binary/project-format or Python wire/API compatibility with V1, as recorded in the first planning report. Confirm before implementing persistence or scripting. If it changes, isolate the compatibility requirement in a decision and test corpus; never damage V1 projects.

## Invariants to preserve

1. One document is the authoritative editable project model. No duplicate editable visualization, Python or numerical model.
2. All committed changes go through one editing authority on the main thread, including UI, scripts and completion of jobs. Preserve generational handles, stable persistent identities, typed actions and queries, snapshot/transactional history and meaningful undo/redo.
3. Data-intensive numerical operations consume validated contiguous data and explicit mappings, without importing application, UI, rendering, database or Python services.
4. Large published arrays are immutable, with explicit ownership, borrowing and retention. External simulation results may remain in their source files rather than being copied into the project.
5. UI and GPU state are derived from the model and accepted results. The application controls scheduling and frame timing; draw code cannot block on disk or a long-running computation.
6. Python stays out of process. Interactive and headless execution invoke the same editing and engineering contracts.
7. Every engineering result has an acceptance status and provenance. Failed, stale or unaccepted results never masquerade as valid data.
8. App startup, composition and shutdown are explicit; the owner can trace creation and destruction.

## Logical source structure

The layout below is a starting vocabulary, retaining useful V1 names. Create directories only when they have real code. These are logical modules, not a mandate for a CMake target or interface for each folder.

```text
CMakeLists.txt
CMakePresets.json
AGENTS.md
docs/
  coding-style.md
  architecture.md
  engineering.md
  roadmap.md
  decisions/             # numbered decisions as approved
assets/                 # pinned design tokens, fonts, icons, theme, shaders
third_party/            # approved vendored code and notices
tools/                  # generators, reference comparisons, packaging
src/
  base/                 # types, checked sizes, errors, logging
  platform/             # Windows files, mappings, pipes, window/platform code
  meta/                 # described-type metadata and generated-code support
  core/                 # document, handles, actions, queries, history
  arrays/               # immutable bulk data, residency and leases
  project/              # persistence, recovery, packs and database
  units/                # physical quantities, conversions
  catalogue/            # property/keyword metadata
  grid/                 # structured geometry and grid addressing
  wells/                # trajectories, well domain model and connections
  eclipse/              # ECLIPSE import, deck and results adapters
  results/              # source identity, indexing, requested/actual dates
  numerics/             # standalone geometry/mesh, discretization, solvers
  flow/                 # engineering adapter and diagnostics
  gpu/                  # SDL GPU resource owners and submission
  scene/                # renderer, camera, geometry/draw packets
  views/                # view model and coordination; not an editing authority
  ui/                   # design tokens and reusable engineering widgets
  shell/                # docking, workspaces, ribbon, commands
  features/             # cohesive feature windows/panes
  work/                 # shared job/request lifecycle and admission
  automation/           # headless commands and script transport
  python/               # out-of-process host bridge and generated API
  app/                  # composition and event loop, not feature logic
python/                 # reusable Python package and kernel code
tests/                  # contracts, data, integration and performance
```

Adjust this layout only when an actual dependency or responsibility makes the change worthwhile. Keep meaningful subsystem names (grid, wells, eclipse) rather than continually relocating code into broad catch-all directories.

## Dependency rules

An allowed dependency is directional. No circular subsystem dependencies. A physical target may contain several logical modules; public headers and inexpensive dependency checks should enforce boundaries as the code grows.

| Module group | May depend on | Must not depend on |
|---|---|---|
| base | Standard library; small approved facilities | Any high-level subsystem |
| platform | base, OS/SDL APIs appropriate to the platform | Project, UI feature or engineering logic |
| units, catalogue, domain value types | base and relevant data definitions | UI, renderer, scripting |
| meta | base, declared field/quantity vocabulary | Individual feature handlers or presentation |
| core | base, meta, stable data identifiers/contracts | UI, renderer, Python, specific solver backends |
| arrays, project, readers | lower-level data contracts, platform, necessary domain metadata | UI, direct device calls or a second editable document |
| numerics | base, approved mathematics/geometry/solver libraries, its own input types | core, UI, GPU presentation, database, Python |
| grid, wells, eclipse, results, flow | lower domain/storage contracts, numerical routines where necessary | UI or presentation-specific GPU state |
| gpu, scene | base, platform, SDL GPU, shader data and render inputs | Editing authority, project loading, ImGui feature logic |
| views, work, features | required lower-level services and narrow read/write interfaces | app singleton; unrelated features' internals |
| ui, shell | UI primitives, documented application interfaces | Solver internals or independent editable scientific state |
| automation, python | shared actions/queries, session/transport and immutable data contracts | An alternate mutation path |
| app | composition of all necessary subsystems | None, but must not become a feature implementation sink |

Some relationships (notably storage versus core, and domain registration) require a small shared contract or composition-time registration. Do not resolve a dependency cycle by pulling the entire Application into lower layers.

Choose physical targets to keep dependency visibility and incremental builds sensible. Initially a tiny app, necessary libraries and focused tests are sufficient. CMake target boundaries and include visibility should be executable checks, not only diagrams.

## Editing, actions and data flow

A user action, CLI operation or Python request resolves at the application boundary to a typed request and invokes the same editing authority. It validates the current session/identity, stages affected changes, maintains history, and publishes a committed change set. Readers see committed state. Do not copy an entire large project for each edit.

A conceptual workflow:

```text
UI / automation / Python
            |
       typed action / query
            |
   editor + validation + history  ---> committed document revision
                                                |
                  snapshot / immutable inputs + version
                                                |
                              worker / numerical computation
                                                |
                              candidate + quality + provenance
                                                |
                             main-thread currentness and acceptance
                                                |
                            derived cache or explicit committed action
                                                |
                              view packet --> renderer / UI
```

Local typed requests do not need gratuitous JSON serialization just to call a handler. Canonical encoding for journals, persistence or external protocols should occur at the relevant boundary. Maintain equivalent semantics between local and remote requests.

Generational handles prevent accidental identity reuse within a session; stable IDs identify persisted objects. Queued work also needs session and input identity. Do not keep raw pointers to editable project records across a mutation or thread boundary. Decide exact store layout only after an actual workload justifies it.

## Described types and the reflective core

V1 used Odin reflection and struct tags to drive object kinds, fields, forms, actions, queries, undo, serialization, Python metadata and tool descriptions. Preserve the capability but change its implementation.

**Leading design (provisional):** compact, build-time schema per described module, generating ordinary typed C++ declarations and field descriptors. Start with a minimal JSON or XML pilot; select the syntax with the owner (JSON with a standard-library Python generator is a reasonable starting option). Existing XML catalogues and Slang reflection keep their own authorities.

- Schema owns static field/type names, stable external keys, defaults, quantities, reference kinds, static descriptions, and necessary persistence/UI metadata.
- Generate typed records, field visitors/descriptors, relevant codecs and external metadata projections. Generated files are deterministic, clearly marked and not handwritten.
- C++ owns algorithms, actions, dynamic checks, validation, availability, and engineering semantics. No executable string expressions, dynamic property bags or string-resolved implementation classes.
- Do not describe an ordinary algorithmic type just to use the schema. Only types actually participating in the reflective contracts need it.
- Avoid duplicate authoritative field lists and defaults. Verify unknown kinds, invalid quantities, duplicate names, missing policy and schema drift.
- Test nested records, optional values, arrays, typed references, enum names, a real action and query, encoding, undo and metadata generation. Verify behavior through a small running program.
- Prefer a field-descriptor/member-pointer approach as a fallback if the code-generation pilot is unnecessarily complex. Do not build a complete general-purpose reflection framework speculatively, or depend on unverified future standard reflection.

The owner must approve this design before broad core implementation.

## Asynchrony and derived state

Unify policies, not every execution mechanism. A mutating job, cached derived computation, file reader and GPU submission can have different execution semantics. They share clear admission, ownership, cancellation, version/currentness and completion rules. Workers receive owned or retained immutable inputs, never the mutable document.

Use one completion path and one terminal disposition per job (accepted, refused/failed, cancelled, superseded). A stop request is not completion. Key results by actual inputs, generation, selected/resolved step and relevant options. Reject superseded work before installing it. Cache valid immutable results only when their identities remain correct. A view cannot label an old result as a new date.

Keep per-feature transient UI state in the feature; keep committed document values in the model. Application host knows how to wire features, not how to implement them.

## Storage, rendering and numerical boundaries

Storage owns array identity, retention, cache/residency, project snapshots and recovery. Use explicit reads/requests/leases rather than getters that sometimes trigger loading. Retain SQLite and LZ4-oriented designs where they serve the requirements, no new format without a reviewed decision. Preserve failure/durability semantics rather than any accidental V1 layout.

Rendering consumes validated packets and GPU resources (coordinates, properties, masks, view/camera and pick mapping). Separate requested, ready and actually presented state; delayed picks must be tied to the exact image identity. Reuse Slang shader algorithms and data conventions after reflection/layout verification. Direct SDL GPU owners are preferable to a speculative generic graphics abstraction.

Numerics accepts geometry or derived connectivity, validated parameters and explicit storage buffers. Meshes, matrices and solver workspaces are not second editable project models. A domain adapter assembles an immutable numerical problem from the document and publishes only accepted results. CPU and GPU backends are introduced on evidence, with actual measured common contracts. Numerical code can be built in an independent test/benchmark executable; it need not link ImGui, SQLite or Python.

## Decisions still to prove

- Schema format, generated surface and transaction/history details.
- Exact array/lease implementation, memory reserve/accounting and retirement behavior.
- Project version/format compatibility obligations, recovery and external API scope.
- Scheduler, cache policy and cancellation granularity under actual workloads.
- Numerical engine boundaries informed by the separate solver/mesh playground.
- Dependency licensing, reproducible packaging, OpenMP runtime and optional GPU deployment.

Record the smallest decision needed for the next reviewed behavior; revisit it with evidence instead of locking all design details before implementation.
