# Kestrel V2 — Engineering standards

The rules in this document concern correctness, reliability and measurable behavior. The coding profile defines syntax; these standards define what the implementation must guarantee.

## 1. Build and dependency discipline

Use CMake presets and Ninja with the selected pinned Windows x64 MSVC/SDK/tool versions. Prefer a simple Task wrapper only if useful and available. Provide debug and optimized-with-symbols configurations, and a documented sanitizer configuration when supported. A compiler/standard-library check must verify the C++23 features actually used, including std::expected. Add compiler/SDK portability checks and actual hardware coverage as the application grows.

Use vendored pinned source for tightly configured/small dependencies such as Dear ImGui docking, ImPlot and existing C libraries where sensible. A pinned manifest-based vcpkg setup is a reasonable default for larger dependencies with build systems; adopt it only after the first dependency rehearsal and owner approval. Keep a single source of truth for pins, hashes, build flags, local patches, licenses and runtime files. Do not introduce several package managers.

Initial setup needs only the dependencies of the approved slice: do not acquire every solver or graphics library in anticipation of future work. Preserve existing pins/assets from V1 when possible so visual and behavior comparisons are meaningful. CUDA, cuDSS and AMGX are optional, not a mandatory user installation. Keep a useful CPU route.

Check actual upstream license terms and redistribution before adding a commercial product dependency; document notices and approved distribution conditions. Qualify OpenMP runtime deployment explicitly, including transitive libraries and runtime interactions. Do not assume a DLL found in a developer installation is redistributable. Verify a clean build/install without a developer PATH, known input versions, artifact manifests and absence of unnecessary runtime dependencies.

Measure clean build, warm leaf-source rebuild, public-header rebuild and focused tests. Optimize observed build bottlenecks with local includes, explicit instantiation, precompiled headers or caching as appropriate. No mandatory unity builds, module system or elaborate caching infrastructure just to initialize the repo.

## 2. Ownership and failure handling

Every resource has a named owner, acquisition contract, permitted thread, and destruction path. Follow "Plain C++ first" in the coding style: a resource that one function acquires is released by a `KESTREL_DEFER` on the next line; a resource that lives longer is owned by a class with a destructor that is neither copied nor moved, unless the application needs to transfer it. Use explicit checked operations for fallible work, and check partial initialization and destruction order.

Document:
- Is a pointer/view required, nullable, borrowed, owned or shared?
- Which owner keeps it alive, and until when?
- What invalidates it (edit, frame reset, cache eviction, file change, session close)?
- What happens if allocation, mapping, I/O, library call or GPU submission fails?

Do not rely on a callback capture, const pointer, a type name such as FrameSpan, or a passing sanitizer run as proof that a lifetime is safe. Keep scratch data local initially. For large scientific arrays, use checked capacity and explicit transfer/lease contracts; specialized allocation is justified by uninitialized bulk allocation, mappings, shared sections, alignment, measured scratch pressure or failure handling, not by aesthetics.

Budget resident arrays, pinned/shared data, cached steps, temporary working memory, matrix/preconditioner/factor workspaces, staging and GPU allocations. Estimate peak overlap before admitting large jobs. Avoid counting the same shared backing twice. Test logical sizes near 2^31 and 2^32 boundaries without allocating huge buffers. Narrow addresses or API sizes only after checking.

## 3. Concurrency and asynchronous publication

- Main thread is the only committed editor. Worker input is owned, copied at a meaningful size, or backed by documented immutable leases.
- Request keys include document/session identity, input revision and source generation; date-sensitive results also capture resolved step and relevant options.
- Shared scheduler admission limits CPU team size, I/O and memory use. Avoid nested waits, unrestricted OpenMP teams alongside the worker pool and unbounded one-off threads.
- Progress, completion and payload publication have explicit synchronization. A stop token/flag is a request, not a guarantee work has terminated.
- Failed, cancelled and stale candidates do not mutate accepted model state. Only the editor can commit a still-current and validated candidate. Release pins and workspaces exactly once.
- Closing a project invalidates publication, releases readers after safe termination, and does not block the frame on avoidable long tasks. Document unavoidable waits and never free memory still in use.

Test with a controllable executor: switch dates A→B→A; edit input, cancel, close/reopen with the same persistent ID and deliver the old result last. Include a single-worker configuration to uncover nested pool deadlocks. Verify error and cancellation paths with actual synchronization, not fixed sleeps.

## 4. GPU and UI correctness

Keep SDL GPU and current Slang sources/ImGui docking where possible. Use checked resource owners, validate shader layout and host sizes, and inspect every acquisition, transfer mapping, pass and submission return. Preserve the last valid resource set until a replacement is successfully installed.

Follow the selected SDL version's actual lifetime/submission contract. Where SDL already defers handle destruction, use that guarantee rather than duplicate it blindly. Fence application-owned staging/readback/reuse as necessary; never free a resource needed by unsubmitted work. Bound and test any retirement queue; do not claim RAII alone proves GPU completion. Device and resource lifetime order must be explicit.

A delayed pick captures image/view ID, projection/camera, viewport dimensions and mapping revision. Reject stale picks, never resolve a pick against unrelated current geometry. Test resize, close, device failure, partial allocation and submission errors. GPU-dependent tests must report unavailable hardware distinctly; a skipped test is not a pass.

Use V1 design assets and screenshots as UI references. Compare both themes, restoration of docking and focus, keyboard/mouse interactions, selection, property editor commit/escape, scroll and layout. Review actual screenshots and interaction state; a similar screenshot alone does not establish parity. Keep idle resource use reasonable.

## 5. Durable persistence

The reference architecture combines metadata and external array packs. A database transaction cannot guarantee durability of separate files without a coordinated write protocol.

Define a clear durable commit point, document ordering and verify all errors: create/append referenced bytes, ensure required flush, commit associated metadata, then expose the saved revision. A saved revision must not clear newer edits. Preserve the last known good revision on failure. Use isolated fixtures and copies, never the user's live project data.

Fault-test writes, flushes, transaction/commit, backup enumeration, lock contention, missing/corrupt packs, disk full and interrupted saves. Check restart/reopen and restore from independent readers where practical. Disable destructive compaction until reachability of current data, backups, recovery state, pending writes and retained readers is proven. A SQL query error must never be interpreted as absence. Do not promise power-loss guarantees based only on process-kill tests.

V1 need not be byte-compatible by default, but stable/versioned V2 formats, migration strategy, unknown-field policy and safe backup/recovery are real design obligations. Decide the exact format and compatibility separately, do not mix unrelated changes with a format migration.

## 6. Numerical make-versus-buy policy

Own the engineering intelligence: reservoir/well physics, domain representations, discretization, boundary conditions, well indices, specialized mesh placement/refinement, time-step policy, validation, provenance and result interpretation.

Prefer proven libraries for general AMG, Krylov solvers, sparse factorization, robust predicates, general meshing and optimization when appropriate. A small custom kernel is reasonable for a genuinely specific requirement, a transparent reference calculation, or a demonstrated advantage; it requires independent validation and maintenance justification.

The available playground work and the V1 hypre experiment must inform library selection. Do not reproduce a difficult algorithm solely to avoid integrating a dependency. Do not integrate every library by default; start with one CPU baseline and real validation fixtures. Evaluate AMGCL, hypre, Eigen or other CPU alternatives and optional AMGX/cuDSS on the same actual workloads, stopping criteria, matrix/RHS, precision and measured setup/solve/copy costs. A library returning success or a low iteration count does not certify engineering accuracy.

For mesh work, preserve structured corner-point representation as appropriate; derive validated cell/connection or face connectivity for computation. Specialized radial or well-conforming meshes may justify owned algorithms; reuse robust primitives instead of writing general-purpose geometry infrastructure speculatively. Check face orientation, positive volume, adjacency, boundary labels, duplicate/invalid connections, degeneracy and conservation. Do not assume every grid suits two-point flux or every matrix suits CG.

## 7. Numerical acceptance and reproducibility

A numerical result is either accepted with evidence, or explicitly unresolved/failed/cancelled/unsupported. Diagnostic-only last iterates may be retained separately and clearly labeled. A failed time step does not advance the accepted simulation. Do not publish plausible-looking quantities in the ordinary result cache.

Every numerical workflow defines:
- The physical equations, units, signs, coordinate and index conventions.
- Input admissibility, assumptions and supported physics.
- Numerical precision, stopping rules, tolerances and expected outputs.
- Independent residual evaluation on the intended equations and relevant conservation/balance checks.
- A measured accuracy budget; convergence of updates is not a substitute for residual or forward-error evaluation.
- Setup/solve/transfer time, peak workspace, status, iterations, cancellation and fallback policy.
- Provenance (model/input fingerprint, solver/library version, controls, precision, relevant execution options).

Do not invent one universal tolerance. Derive tolerances from engineering significance, input precision and reference/mesh/time refinement. Use stricter tiny exact controls; distinguish floating-point tolerance from acceptance of an engineering approximation. Keep a deterministic serial reference and test alternate thread counts/backends against appropriate numerical bounds, not unjustified bitwise equivalence. Check symmetry/definiteness and preconditioner compatibility for PCG; select a suitable nonsymmetric algorithm where needed. No unconditional fast math.

### Required early numerical reference cases

- The V1 review reproduced a three-cell recirculation stress case (sole injection/production rate 10, exact allocation 10 and outlet travel time 0.3 s). At large internal return flow, the current routine can reach its sweep limit and report a wrong last iterate. Preserve a regression fixture and ensure every consumer receives a correct accepted result or an explicit rejection. This is a synthetic issue, not evidence of its frequency in field data. Review the actual case and solver contract before replacing the algorithm.
- Start a well-test engine with tractable single-phase radial pressure transients, known analytical/reference solutions, correct reservoir-condition units, drawdown/buildup and rate events, mass balance and pressure derivative checks. Expand to heterogeneous, anisotropic and geometrically difficult cases only with appropriate reference tests.
- Use independent ECLIPSE/PORV, relevant simulator or analytical controls for grid geometry, connection and flow diagnostics. Keep known convention differences explicit.

## 8. Testing and verification

V1 is a behavioral reference, not universal truth. Reuse its fixtures, reference outputs, scripts, shaders, test intent, catalogues and Python logic. Pin the reference revision and record the input and configuration. Do not reproduce a known bug for parity.

| Test type | Required evidence |
|---|---|
| Unit/contract | Correct result, invalid inputs, invariants and failure outcome |
| Domain/reference | Exact identifiers/units; physically justified numeric tolerances |
| Differential | Same input/workflow against V1 or independent reference; explained differences |
| Integration | Actual read/edit/save/reopen path, no duplicate model |
| Lifetime/concurrency | Partial initialization, cancellation, stale completion, shutdown and leaks |
| GPU/UI | Real hardware/scripted behavior and human visual inspection where relevant |
| Performance | Equivalent workload and configuration, wall time, memory, warm/cold distinction |
| Packaging | Clean installation, dependency/runtime reconstruction and headless + GUI smoke |

Use a pinned test framework (Catch2/doctest or a small existing harness, choose one after bootstrap review) and CTest. Add focused tests with each behavior. Use ASan and relevant compiler diagnostics where available; document limitations and do not treat sanitizers as a substitute for design. Run real GPU tests and larger reference datasets before promoting relevant milestones. Track performance regression rather than optimizing hypothetical bottlenecks.

When changing numerical code, record the exact data, commands, residuals, tolerance, acceptance and memory/time. Do not compare iteration counts across mismatched configurations. When changing UI, record both state and representative screenshots. Any intentionally changed behavior, deferred feature or unsupported input must be explicit in the review/roadmap ledger.
