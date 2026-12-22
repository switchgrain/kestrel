# Kestrel V2 — C++ profile and coding style

Status: initial project policy, to be validated during the foundation milestone.

The goal is one recognizable dialect: plain C++, closer to C and Odin than to idiomatic modern C++. Readability and explicit control flow matter more than cleverness, generality or convention.

## Plain C++ first

This section outranks the rest of the document. Where a later section or common C++ practice disagrees with it, this section wins.

Kestrel is an engineering application, not a C++ framework or a demonstration of language features. The owner reads every line and must be able to understand the application code without specialist knowledge of C++. **Complexity is itself a defect.** Having fewer ways to do a thing is a feature: it is what makes code predictable for the owner, for agents writing it and for agents reviewing it.

- **Data is structs, behaviour is functions.** A method is fine where it reads naturally. A class is for something that must protect an invariant or own a resource for a long time, not the default shape of code.
- **Clean up next to where you acquire.** In a function, write `KESTREL_DEFER { release(thing); };` on the line after acquiring `thing`, as `defer` in Odin and Go. Do not build a type to release something that one function acquires and releases.
- **A long-lived owner is a class with a destructor that can be neither copied nor moved.** It is filled in by an `open` or `create` function that returns a `Result`, and it lives where it is declared. Write a move constructor or move assignment only when the application actually moves the object, and say where in the review.
- **Kestrel rarely writes a template.** Using the standard library's (`std::vector`, `std::span`, `std::expected`, `std::format`) is ordinary. Writing one is right when it removes real duplication or makes concrete code simpler to read, and the review says which. The ones in use are listed below.
- **No C++ gymnastics.** Perfect forwarding, concepts, `consteval` and other compile-time programming, CRTP, policy classes, SFINAE, custom type erasure, custom deleters and allocators, and operator overloading outside mathematics types are not banned, but none of them is a default. Each use must make a concrete piece of code simpler than the plain alternative, and the review shows that alternative.
- **A macro is fine where it is simpler than the alternative**, named `KESTREL_...`. Capturing the file and line of a call is such a case.
- **Do not guard against every theoretical misuse.** Internal code has few callers, all in this repository. Check what comes from outside (files, the command line, the operating system, a library's return value), and what has actually gone wrong. Do not add states, types or checks for a misuse nobody can reach.
- **Prefer removing a state to managing it.** If an object can be empty, moved-from or half-open, first ask whether it needs to exist as an object.
- **When the simple version gives up some convenience or generality, take the simple version** unless a requirement that exists today says otherwise.
- **Hard numerical and infrastructure problems go to established libraries**, not into Kestrel.

The aim is to control complexity, not to forbid useful parts of the language. A feature earns its place by making a concrete piece of Kestrel simpler; the review states the problem and why the plain solution falls short. "It is the idiomatic way" is not a reason.

Templates and macros in use, each written once in `base`:

| Name | For |
|---|---|
| `Result<T>` | An alias for `std::expected<T, Error>` |
| `KESTREL_DEFER` | Runs a block when the enclosing scope ends |
| `KESTREL_DEBUG`, `KESTREL_INFO`, `KESTREL_WARNING`, `KESTREL_ERROR` | Log a line with the caller's file and line |

## Language and toolchain

Target C++23, Windows x64, MSVC as the initial production toolchain. Qualify clang-cl as an additional check; it need not block the first bootstrap if unavailable. Pin the actual compiler, SDK, CMake, generator and dependencies. Disable language extensions where practical and verify required features with small compile/link tests. Start with ordinary headers and source files. Do not depend on preview reflection or modules.

If a required C++23 facility is unavailable, report it and propose a narrow fallback or toolchain adjustment; do not silently downgrade the whole project or implement a broad substitute. Use warnings as errors for first-party code, with narrowly documented exceptions. Do not impose first-party warning flags on vendor source.

## The language profile

| Default | Use with justification | Avoid by default |
|---|---|---|
| Values, structs, methods and free functions | Virtual interfaces for real interchangeable implementations | Deep inheritance, object-per-cell modeling |
| `KESTREL_DEFER` in a function; a non-copyable, non-movable class with a destructor for a long-lived owner | A movable owner where the application moves it; shared ownership for independently expiring immutable payloads | Custom deleters, hand-written move operations "for completeness", owning raw pointers with no stated release |
| vector, array, span, string, string_view | Specialized arrays, allocators and arenas when required | Reimplementing standard containers speculatively |
| expected, optional, enum class | variant for a genuine finite set of alternatives | Error strings as control flow; silent failure |
| Named captures, straightforward loops | Stored callables, range pipelines, type erasure | Escaping reference captures, dense nested range expressions |
| The standard library's templates; `constexpr` constants | A template of Kestrel's own that removes real duplication | Concepts, compile-time programming, CRTP/policy frameworks, template tricks |
| Composition and narrow interfaces | Operator overloading for math, Pimpl at actual ABI/build boundaries | Service locator, blanket Pimpl, speculative plugins |
| Expected errors as typed results | Exceptions for unexpected/foreign failures at defined boundaries | Coroutine framework, lock-free queues or modules before justified |

The middle column needs a stated reason in review. The right column is avoided unless the review shows it makes concrete code simpler.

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

Pin clang-format. Starting configuration: LLVM base, four-space indentation, 120-column limit, braces on control-flow bodies, left-aligned pointer markers, no namespace indentation, no compressed control flow. Validate the actual formatter keys for the pinned release and review a sample diff before adopting it. Formatting is mechanical; do not run unrelated reformatting during a feature change.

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

- Own small values directly. Use `std::unique_ptr` with its default deleter for an object made with `new`/`make_unique`. A raw pointer is a nullable borrow or a handle from a C library; when it is a handle this code must release, the `KESTREL_DEFER` or the destructor that releases it is in plain sight. A reference is a required borrow. A span/string_view borrows; neither extends lifetime.
- A class that owns a resource deletes its copy constructor and copy assignment, which also removes its moves. It is not made movable unless the application moves it.
- Prefer the rule of zero when a type's members already own resources correctly. Use by-value inputs for cheap values; const references/spans for borrowed data.
- Published scientific arrays are immutable. Use explicit cloning for expensive copies and explicit leases for cross-thread access. Copying a view or lambda capture does not copy the backing allocation.
- Do not expose a mutable data alias that can outlive publication.

```cpp
void fill_cells(std::span<f64> output, const GeometryView& geometry);
[[nodiscard]] Result<ArrayId> publish(OwnedArray values);
```

The names above illustrate contracts, not mandatory prebuilt abstractions. Start with standard values/containers; introduce bulk storage types at the array-store milestone.

A local synchronous lambda can capture named references. Deferred work should move an owned record (including any necessary leases) into its closure. Avoid blanket capture lists, naked this captures in queued work, and references into mutable or frame-scoped buffers. Allow a narrowly documented synchronous capture when clearer.

## Errors, assertions, and numeric types

Use the project's `Result<T>`, which is `std::expected<T, Error>`; keep Error code plus useful user/developer context. Use [[nodiscard]] on functions that return a `Result`; the build rejects a discarded one. Use optional for legitimate absence, not a failure that requires explanation. Distinguish pending/cancelled/failed from accepted numerical results.

```cpp
[[nodiscard]] Result<Grid> load_grid(const std::filesystem::path& path);
```

Expected invalid inputs, unsupported features, I/O and solver failures are explicit results. Enable exceptions for standard/foreign interoperability. Catch and translate at appropriate library, job, action and host boundaries. Never unwind through a C callback or parallel region. A destructor releases resources; an explicit checked operation performs a save, submit or commit. Do not mark allocating functions noexcept without reason. Keep recovery from allocation failure and transaction integrity explicit.

Use assertions for established programmer invariants, not checks required for external files, GPU calls or engineering inputs. Validate those in release mode. Avoid side effects in assertions.

Define familiar fixed-width aliases i32/u32/i64/u64/f32/f64 in a small base header if accepted during bootstrap. Use fixed-width types for wire/storage and documented domain indices, size_t when interacting with valid native container sizes. Distinguish active/global/local cell identifiers and persistent IDs. Check overflow before multiplying, adding or narrowing. Use double for engineering arithmetic unless a justified precision policy says otherwise; float for compact properties/rendering where appropriate. Never enable fast math globally.

## Readability, dependencies and enforcement

Use ordinary loops and named helpers when they are clearer than ranges or nested lambdas. Do not create an abstraction for every repeated line. Prefer short, cohesive scopes; split large functions at meaningful responsibilities rather than arbitrary line limits.

Comments explain why a decision was made, nonobvious behavior, ownership and lifetime, domain assumptions and units, platform requirements, numerical algorithms and invariants, and important failure behavior. Document public contracts and performance-sensitive decisions.

Do not narrate ordinary control flow, explain a standard language construct, or gloss a name that already says it: `info` in a log level needs no comment. A reader is assumed to be an experienced developer; what they lack is the reason, not the meaning of the line.

Keep heavy third-party headers local to their consumers when possible. ImGui is allowed in its UI/render integration; solver internals should not spread into UI or document headers. No cross-language shim solely to hide a native C++ API; isolate dependencies at meaningful subsystem boundaries.

Enforce with pinned clang-format, compiler warnings, selected clang-tidy diagnostics and tests. Start with a small useful check set (ignored results, narrowing, dangling handles/views, use-after-move, accidental expensive copies where tooling supports them). Tune noise on actual code. Architecture and semantic lifetime rules still need review; do not claim a lexical script proves safety. Use no new custom lint infrastructure unless it solves a recurring issue.
