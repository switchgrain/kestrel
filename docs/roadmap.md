# Kestrel V2 — Implementation roadmap

Status: proposed; no phase is complete or automatically authorized. Update completion only after owner acceptance.

## Strategy

Build a separate C++ application against a pinned, buildable Odin V1 reference. Start with thin foundations, validate them in real vertical slices and expand the architecture only as required. Keep V1 operational and its assets/tests accessible; no live shared editable project model, no piecemeal cross-language migration of the core.

The sequence below is the recommended dependency order, not a commitment to a particular calendar. Each phase consists of small reviewed changes. Owner comprehension, validated behavior and resource correctness govern progress. Record deliberate scope differences rather than silently omitting V1 functionality. New advanced numerical work has an independent track.

## Phase 0 — Foundation

### 0A. Bootstrap the repository (first task)

**Scope:** establish a reproducible minimal C++ project and the working agreement. No application subsystem implementation yet.

1. Read all five policy documents. Confirm the destination of the separate V2 repository with the owner; never reuse or overwrite the Odin repository.
2. Inspect the actual local toolchain and V1 baseline. Record the verified V1 revision, tool versions, reference instructions and available assets/fixtures in a short decision/note. Do not claim the old report's SHA is current without checking.
3. Initialize the new repository (local Git if authorized), install these documents at their stated paths, create a minimal source/test layout, CMakeLists.txt, CMakePresets.json and .gitignore. Keep machine-specific configuration separate. Do not publish or create a remote unless requested.
4. Propose a concrete compiler/SDK pin, Windows x64 C++23 mode, formatter config and small test framework/harness. Verify the available compiler and standard-library facilities, including span and expected, by compiling simple examples or configure-time probes. Check actual ignored-result diagnostics. If something is unavailable, report the concrete blocker and proposed fix.
5. Create only a tiny executable and focused smoke test needed to demonstrate configure, build, run and test. Define first-party warning policy and debug and optimized-with-symbols presets. Document repeatable commands. Provide an ASan configuration if supported; otherwise state the limitation. Pin any tools needed now; no speculative solver dependencies.
6. Run configure/build/test from a clean generated-output directory, verify .gitignore, and record the actual results and limitations. Review formatting with small representative code. Measure a warm leaf rebuild and focused test as an initial baseline.
7. Provide a review packet and walkthrough of the build graph, presets, source layout and test. Stop.

**Deliverables:** buildable local skeleton; the five policy files; verified compiler/standard-library report; formatter configuration; repeatable bootstrap commands; one minimal passing test where the environment permits; list of unavailable tools or unresolved approvals.

**Out of scope:** SDL/ImGui implementation, full CI infrastructure, memory framework, project/core, reflection system, simulation or porting production functionality. Avoid downloading large dependencies before needed.

**Owner gate:** approve naming/formatting, compiler/standard, build/test commands and repository layout. The owner can reproduce the build, locate source/tests and explain what the first-party build does. Only then approve 0B.

### 0B. Minimal desktop host

**Goal:** get a small real Kestrel window on screen early.

- Read V1 startup/platform, shell, docking, theme/token and shader initialization paths. Pin matching SDL3, Dear ImGui docking and necessary backend/configuration assets.
- Implement explicit host/window/device/ImGui initialization and teardown with checked failures. Show a minimal familiar shell, real docking interaction and the existing visual identity; no full ribbon or fake commands required.
- Use a small Slang target/pipeline or known fixture to check binding and rendering integration. Include a headless launch path that creates no GPU/window.
- Test partial initialization, resize, cleanup and layout restoration; inspect actual screenshots in both themes. If hardware unavailable, separate build evidence from missing live validation.

**Owner gate:** can explain the frame loop and resource creation/destruction order, perform the dock action, and understand the failure path. Approve before expanding UI or GPU abstractions.

### 0C. Described-type and editing pilot

**Goal:** retire the largest language-specific design uncertainty before implementing the full core.

- Pick actual V1 records with a nested value, reference, enum and array, plus one real action/query. Review the source and existing tests.
- Trial a small compiled per-module schema (JSON/XML syntax to be chosen), generate typed records and metadata; use a simple field-descriptor alternative only if needed to compare genuine trade-offs.
- Demonstrate one editing path, validation, query, encoding/decoding, undo/redo and metadata projection for a property form and external API. A tiny isolated driver or shell-integrated inspector is sufficient.
- Test missing/invalid fields, unresolved references, default values, failed edits, nested or grouped undo where relevant and deterministic generated output. Show that unsupported operations are explicit. Measure build and generator costs.
- Agree a simple source-of-truth diagram, what belongs in schemas and what remains handwritten. No generalized execution DSL or broad reflection library.

**Owner gate:** approve the schema mechanism, typed error/identity/ownership contracts and mutation protocol; can trace a field from declaration to running edit and history. If the pilot fails, simplify/revisit before moving on. No mass generation or full application core before this gate.

## Phase 1 — First real domain data

**Depends on:** 0A and 0C (0B already approved before progressing in the main plan).

Implement the minimum real document types, units, immutable data storage and ECLIPSE EGRID/INIT reading required for one representative model. Reuse existing catalogues/reference fixtures, not generated Odin code directly. Preserve indexing, coordinates and geometry conventions. Bring up the required work/array ownership contracts with actual use cases.

**Exit:** a real model imports and is queried in headless mode; cell counts, active/global IDs, properties and geometry/PORV comparisons pass justified checks. Invalid/truncated input fails cleanly. Owner traces one cell and its property from binary input to typed domain representation.

## Phase 2 — First integrated scientific visualization

**Depends on:** 0B, Phase 1.

Reuse the existing Slang face-generation/rendering design and camera math where validated. Implement orbit, zoom, property display, pick and a minimal property inspector with the actual authoritative document. Preserve GPU buffer layouts/precision, checked sizes, orientation and view identity. No demo-only hardcoded project model.

**Exit:** a representative real V1 reservoir dataset appears in the new workspace, is interactively navigable and pickable, and the headless query agrees with the selected cell and property. Exercise resize, pending pick, failure and cleanup. Owner traces input data to GPU image and selection back to the document. Review geometry reference cases before optimizing.

## Phase 3 — Document editing, persistence and coherent work lifecycle

**Depends on:** Phase 2 and the editing pilot.

Expand the core through real tree/property workflows, undo/redo, selection and edit validation. Introduce the array-store/persistence design only now as far as needed: explicit residency, leases, saving, versioning, recovery and a minimal durable workflow. Decide compatibility obligations before writing any format. Keep test projects isolated.

Consolidate cancellable import/load tasks, versioned completion, stale result rejection and resource accounting as required. Do not then build a second scheduling system for each new feature. Work coordination expands alongside each feature; correctness applies from the first asynchronous path, not just this phase.

**Exit:** edit a real model/property, undo/redo, save/close/reopen and recover or refuse safely under injected failure. Switch projects during work with no stale publication. Owner explains the commit point, identity, data retention and cancellation. No compaction until all reachability rules and tests are established.

## Phase 4 — Established visual and engineering workflows

**Depends on:** Phase 3. Restore breadth one complete workflow at a time.

Suggested order (revise using actual dependencies):
- wells and trajectories, intersections/sections;
- property statistics, histograms/crossplots, maps and filtering;
- multiple views, linked cameras, selection and inspectors;
- simulation case/result sources, summary curves and requested-versus-resolved time;
- richer editing, docking/workspace restoration and the established ribbon.

For each slice, define V1 reference behavior, add independent domain tests where meaningful, then verify real UI interaction and screenshots. Add cache, memory and scheduling machinery only with a concrete user, preserving the shared contracts. Establish performance baselines on small and larger real workloads.

**Exit:** the owner can carry out a representative reservoir analysis workflow; all claimed features have evidence and visible unsupported states for deferred features. Concurrent dates/views, cancellation, stale picks and source invalidation are tested.

## Phase 5 — Flow diagnostics and other numerical workflows

**Depends on:** relevant results, grid, work and display contracts; pilot numerical track may start independently.

Port validated flow/geometry algorithms only with independent numerical acceptance criteria. Reproduce and fix the V1 cyclic-flow nonconvergence publication issue. Expand diagnostics, trajectories/connection models and related calculations only as supported. Integrate the independent well-test engine when its contracts and analytical cases pass; treat upscaling, full-system simulation and advanced optimization as scoped future capabilities, not mandatory initial parity.

**Exit:** accepted engineering results have quality/provenance metadata; invalid, unconverged, stale and cancelled calculations cannot appear as ordinary results. Known-answer cases, conservation, reference comparisons and measured resource limits pass; owner can explain the equation and acceptance path.

## Phase 6 — Automation, Python and notebooks

**Depends on:** real core, persistence and required domain services.

A small metadata/external API experiment already occurs at 0C; do not defer checking API generation entirely. Restore the independent Python kernel, transport and immutable shared-array access against real workflows. Reuse applicable Python code, and decide wire/API compatibility before promising it. Validate mapping lifetime and process death, cancellation, version/capability negotiation and typed action behavior.

Restore notebook graph, editing, table/chart outputs, custom analysis and script-driven workflows in successive reviewed slices. No duplicate editable model or alternate mutation authority.

**Exit:** an external script and notebook can execute a real analysis, query/edit the same project and release resources safely even on termination. User-visible project state and scripted data agree. Document intentional API differences.

## Phase 7 — Parity, hardening and release

Review the full V1 capability ledger and decide which deferred features are required for the target release. Include applicable deck editing/export, advanced views, chart/table behavior, external simulator control and any other scope that actual V1 inventory establishes. Preserve the original code and executable for comparison and rollback.

Re-run reference data, fault-injection, GPU, large-data, performance and clean-machine packaging tests. Verify required toolchain/runtime/driver support, licenses and notices. Validate any versioned project migrations on isolated copies. Test on a machine without developer environment variables or optional NVIDIA tooling. Do not claim production readiness merely because screenshots match.

**Exit:** each promised workflow has evidence; unresolved limitations are explicitly approved; owner can carry out real workflows, debug key paths, restore a project and explain the architecture. Decide cutover explicitly. Never retire V1 automatically.

## Track N — Independent numerical/mesh engine

May advance in an independent implementation environment after the base toolchain/conventions are settled, within the same owner-review limits. This is a parallel architectural track, not permission for unlimited concurrent code generation.

| Step | Outcome and exit |
|---|---|
| N0 | Bring in the newest solver/mesh playground as reference. Inventory actual source, equations, tested matrices, mesh fixtures, solver options, timings, validation and deployment assumptions. Record unknowns; no full transplant. |
| N1 | Small analytical radial single-phase well-test control; consistent units, rates, boundary conditions, pressure/derivative and mass balance. Use a proven CPU solver baseline or an independently checked small direct reference. |
| N2 | Validated mesh/cell connectivity and sparse assembly for real need; compare with analytical/manufactured cases and reference geometry. Add well/fault refinement only with tests. |
| N3 | Reproducible comparison of CPU solver candidates (e.g. hypre, AMGCL, Eigen or appropriate alternatives) on the available corpus. Compare true residual, accepted outputs, setup/solve time, memory, parallel runtime and failure status. Select a baseline, not every backend. |
| N4 | Optional GPU backends such as cuDSS/AMGX where measured use cases justify their integration. Establish transfer, factor/setup reuse, GPU limits, fallback and deployment. |
| N5 | Adapt the engine to the document/work system, preserving independent numerical tests. Define and execute a well test, plot accepted result/quality, persist/reopen per approved product scope. No second editable project model. |

The precise numerical order may change after N0 inspection; use actual playground findings rather than the older reports' assumptions. Do not postpone validation of early cyclic and radial controls until after substantial solver or visualization work.

## Review and scope ledger

For each phase or real workflow add a short entry (may live in this file or an adjacent tracked note):

| Item | Record |
|---|---|
| Scope | Observable outcome, prerequisites, explicit deferrals |
| Reference | V1 commit/files/tests, independent data and expected behavior |
| Design | Approved decisions, ownership, alternatives |
| Verification | Commands/results, measurements, skips, failure tests |
| Deliberate difference | Old vs new behavior, reason, owner approval |
| Acceptance | Owner approval, date, remaining risks |

No milestone advances automatically. Technical success is evidence for owner acceptance, not permission to begin the next phase.
