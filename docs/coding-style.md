# Kestrel V2 — C++ profile and coding style

Status: initial project policy, to be validated during the foundation milestone.

The goal is one recognizable dialect of modern C++. Readability, ownership and explicit control flow matter more than cleverness. Prefer Odin-like simplicity with the language features that remove real friction.

## Language and toolchain

Target C++23, Windows x64, MSVC as the initial production toolchain. Qualify clang-cl as an additional check; it need not block the first bootstrap if unavailable. Pin the actual compiler, SDK, CMake, generator and dependencies. Disable language extensions where practical and verify required features with small compile/link tests. Start with ordinary headers and source files. Do not depend on preview reflection or modules.

If a required C++23 facility is unavailable, report it and propose a narrow fallback or toolchain adjustment; do not silently downgrade the whole project or implement a broad substitute. Use warnings as errors for first-party code, with narrowly documented exceptions. Do not impose first-party warning flags on vendor source.

## The language profile

| Default | Use with justification | Avoid by default |
|---|---|---|
| Values, structs, methods and free functions | Virtual interfaces for real interchangeable implementations | Deep inheritance, object-per-cell modeling |
| RAII, move-only resource owners | Shared ownership for independently expiring immutable payloads | Owning raw pointers, manual lifetime protocols |
| vector, array, span, string, string_view | Specialized arrays, allocators and arenas when required | Reimplementing standard containers speculatively |
| expected, optional, enum class | variant for a genuine finite set of alternatives | Error strings as control flow; silent failure |
| Named captures, straightforward loops | Stored callables, range pipelines, type erasure | Escaping reference captures, dense nested range expressions |
| Simple templates and concepts, constexpr data | More complex generic machinery at a real boundary | CRTP/policy frameworks and template tricks without a demonstrated need |
| Composition and narrow interfaces | Operator overloading for math, Pimpl at actual ABI/build boundaries | Service locator, blanket Pimpl, speculative plugins |
| Expected errors as typed results | Exceptions for unexpected/foreign failures at defined boundaries | Coroutine framework, lock-free queues or modules before justified |

These are defaults, not a syntax blacklist. An exception should state the concrete problem, why the ordinary solution is inadequate and how it will be tested.

## Naming and formatting

| Element | Convention | Example |
|---|---|---|
| Types, concepts, enum types | PascalCase | GridGeometry, CellIndex |
| Functions, methods, parameters, local variables | snake_case | cell_volume, pore_volume |
| Struct fields | snake_case | active_count |
| Private class fields | snake_case with trailing underscore | device_ |
| Enum values | snake_case | SolveStatus::converged |
| Named constants | UPPER_SNAKE_CASE where useful | CHUNK_SIZE |
| Namespaces, files, directories | snake_case | kestrel::grid, cell_geometry.cpp |
| Project macros | KESTREL_UPPER_SNAKE_CASE | KESTREL_ASSERT |

Use meaningful names and domain vocabulary. Booleans should read naturally (is_valid, has_data). Include units/coordinate spaces in names when ambiguous (pressure_pa, elevation_m). Prefer full words unless abbreviations are conventional (ijk, csr, poro).

Pin clang-format. Starting configuration: LLVM base, four-column tab indentation, 120-column limit, braces on control-flow bodies, left-aligned pointer markers, no namespace indentation, no compressed control flow. Validate the actual formatter keys for the pinned release and review a sample diff before adopting it. Formatting is mechanical; do not run unrelated reformatting during a feature change.

Use .hpp/.cpp for first-party C++. Headers are self-contained; #pragma once; include the corresponding header first, then project, third-party and standard headers in consistent groups. No using namespace in public headers. Put nontrivial implementation in .cpp and file-local helpers in anonymous namespaces. Header templates and tiny accessors are natural exceptions. Include what you use; avoid transitively relying on unrelated headers.

## Structs, classes, methods

A struct usually represents a transparent value or a documented non-owning view. A class owns a resource, controls state transitions or enforces invariants. Both can have methods. Do not add getter/setter layers to plain data merely to imitate object-oriented code.

```cpp
namespace kestrel::grid {

struct GridDims {
    i32 nx = 0;
    i32 ny = 0;
    i32 nz = 0;

    // Validate dimensions and checked multiplication before using this count.
    [[nodiscard]] Result<i64> cell_count() const;
};

struct CellGeometryView {
    std::span<const f64> pillars;
    std::span<const f32> corners;

    [[nodiscard]] Result<Vec3> cell_center(CellIndex cell) const;
};

} // namespace kestrel::grid
```

Use member functions for behavior naturally associated with the type. Free functions are appropriate for pure algorithms or operations combining independent types. Prefer direct calls to concrete implementations; extract interfaces after meaningful alternatives emerge. No virtual dispatch or independent allocation per reservoir cell or connection. Keep bulk properties in flat arrays.

## Ownership and copying

- Own small values directly. Use unique_ptr for exclusive dynamic ownership. Raw pointer means nullable borrow or explicitly documented foreign handle; reference means required borrow. A span/string_view borrows; neither extends lifetime.
- Resource classes are normally move-only. Implement ownership transfer correctly (clear the source handle; release any destination resource), or use a standard owner. Do not rely on memberwise moves of raw owning handles.
- Prefer the rule of zero when a type's members already own resources correctly. Use by-value inputs for cheap values and intentional transfers; const references/spans for borrowed data.
- Published scientific arrays are immutable. Use explicit cloning for expensive copies and explicit leases for cross-thread access. Copying a view or lambda capture does not copy the backing allocation.
- Do not expose a mutable data alias that can outlive publication.

```cpp
void fill_cells(std::span<f64> output, const GeometryView& geometry);
[[nodiscard]] Result<ArrayId> publish(OwnedArray values);
```

The names above illustrate contracts, not mandatory prebuilt abstractions. Start with standard values/containers; introduce bulk storage types at the array-store milestone.

A local synchronous lambda can capture named references. Deferred work should move an owned record (including any necessary leases) into its closure. Avoid blanket capture lists, naked this captures in queued work, and references into mutable or frame-scoped buffers. Allow a narrowly documented synchronous capture when clearer.

## Errors, assertions, and numeric types

Use a project Result<T> convention built on std::expected<T, Error> if supported; keep Error code plus useful user/developer context. Use [[nodiscard]] on fallible function declarations and verify ignored-result diagnostics. Use optional for legitimate absence, not a failure that requires explanation. Distinguish pending/cancelled/failed from accepted numerical results.

```cpp
[[nodiscard]] Result<Grid> load_grid(const std::filesystem::path& path);
```

Expected invalid inputs, unsupported features, I/O and solver failures are explicit results. Enable exceptions for standard/foreign interoperability. Catch and translate at appropriate library, job, action and host boundaries. Never unwind through a C callback or parallel region. A destructor releases resources; an explicit checked operation performs a save, submit or commit. Do not mark allocating functions noexcept without reason. Keep recovery from allocation failure and transaction integrity explicit.

Use assertions for established programmer invariants, not checks required for external files, GPU calls or engineering inputs. Validate those in release mode. Avoid side effects in assertions.

Define familiar fixed-width aliases i32/u32/i64/u64/f32/f64 in a small base header if accepted during bootstrap. Use fixed-width types for wire/storage and documented domain indices, size_t when interacting with valid native container sizes. Distinguish active/global/local cell identifiers and persistent IDs. Check overflow before multiplying, adding or narrowing. Use double for engineering arithmetic unless a justified precision policy says otherwise; float for compact properties/rendering where appropriate. Never enable fast math globally.

## Readability, dependencies and enforcement

Use ordinary loops and named helpers when they are clearer than ranges or nested lambdas. Do not create an abstraction for every repeated line. Prefer short, cohesive scopes; split large functions at meaningful responsibilities rather than arbitrary line limits.

Comments explain why, units, assumptions, lifetime, error behavior and nonobvious algorithms. Avoid comments that restate obvious code. Document public invariants and performance-sensitive decisions.

Keep heavy third-party headers local to their consumers when possible. ImGui is allowed in its UI/render integration; solver internals should not spread into UI or document headers. No cross-language shim solely to hide a native C++ API; isolate dependencies at meaningful subsystem boundaries.

Enforce with pinned clang-format, compiler warnings, selected clang-tidy diagnostics and tests. Start with a small useful check set (ignored results, narrowing, dangling handles/views, use-after-move, accidental expensive copies where tooling supports them). Tune noise on actual code. Architecture and semantic lifetime rules still need review; do not claim a lexical script proves safety. Use no new custom lint infrastructure unless it solves a recurring issue.
