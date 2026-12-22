# Kestrel V2 — Agent instructions

Kestrel is a native scientific desktop application for subsurface and reservoir engineering. V2 is a deliberate C++ reimplementation of the working Odin application (V1), not a mechanical translation. The owner must be able to understand, trust, and evolve every major subsystem.

## Read before working

- [Coding style and C++ profile](docs/coding-style.md)
- [Architecture and boundaries](docs/architecture.md)
- [Engineering standards](docs/engineering.md)
- [Roadmap and review gates](docs/roadmap.md)

These are the starting project policies. Approved decisions supersede these documents only when explicitly recorded and the affected policy is updated. A proposal or old V1 design note is not automatically a V2 requirement.

## Non-negotiable direction

- C++23 is the intended baseline, subject to a demonstrated working compiler and standard library. Windows x64 first.
- Keep SDL3, SDL GPU, Dear ImGui docking, ImPlot where useful, Slang, and the established Kestrel visual design. No UI toolkit replacement or product redesign.
- Keep the Odin repository and executable usable as independent references. Do not modify them or write to their live project folders unless separately authorized.
- Preserve one authoritative project model and one editing authority. UI, scripts, and automation use the same actions. Workers produce candidates; the editor decides whether to commit.
- Engineering computation is independent of UI, GPU rendering, persistence and scripting. Prefer established numerical and geometry libraries for foundational algorithms; own Kestrel's domain-specific engineering.
- Correctness, predictable ownership, and understandable design outrank the number of features or lines delivered.

## Work protocol

1. **Scope.** Read the active milestone, relevant V1 files/tests, and approved decisions. Identify one observable outcome, expected files, exclusions, invariants, ownership and failure paths. Do not invent requirements from a roadmap heading.
2. **Design.** For a new public contract, dependency, format, numerical convention, threading model or ownership rule, present a short design and simpler alternative before implementation. Seek owner approval. For an ordinary change within an approved contract, proceed without another ceremony.
3. **Implement.** Make one coherent change. Keep source changes and generated/vendor changes distinguishable. Use the simplest implementation consistent with the contract. Add tests for success, invalid input and relevant failure/cancellation. Do not add speculative frameworks or unrelated cleanup.
4. **Verify.** Build and run the agreed checks. Report exact commands, results and skips. Compare against V1 or an independent oracle when applicable. Do not weaken a test, replace a golden output, relax a numerical tolerance or silently skip a failure to make it pass.
5. **Review.** Supply a short walkthrough of the important code, with file references, data flow, ownership, failure paths, and evidence. State deviations, unfinished behavior and any remaining risk. Show how to reverse the change. Explain generated code and its authority when affected.
6. **Stop.** Wait for explicit owner acceptance before starting the next foundational change or advancing a milestone. A successful build is not acceptance. Never approve your own architecture on the owner's behalf.

Aim for about 100–300 handwritten changed lines per review when natural; this is a review aid, not a limit or reason to split code artificially. Agree on the scope of larger coherent changes. Keep only one owner-facing implementation change in flight initially. Do not launch a parallel implementation effort or update unrelated files without approval.

## Coding and safety checklist

- Follow the approved profile, plain C++ first: ordinary values, functions and straightforward loops, and cleanup written next to acquisition. Do not copy large data accidentally.
- Explain every lifetime crossing a thread, frame, device, process or callback boundary. Never capture a borrowed span or reference in deferred work unless its lifetime is explicitly guaranteed.
- All externally sourced sizes, indices and API statuses must be checked in release builds. Assertions are for established internal invariants.
- Do not hide I/O in getters or draw code. Do not publish stale, failed, cancelled, unconverged or unvalidated scientific results as accepted.
- Preserve numeric units, index domains, coordinate conventions and source provenance. Do not enable fast math or narrow precision without evidence and approval.
- Prefer standard library facilities and pinned, proven dependencies over custom replacements. Do not add a new library just because its API looks convenient; explain cost and licensing/distribution implications.
- Keep UI behavior and theme faithful to V1; record intentional differences. Unsupported functionality must be reported, not silently simulated.
- Never commit credentials, machine-specific absolute paths, proprietary sample data without permission, or generated build outputs. Preserve third-party notices.

## Reviewing

This applies to every reviewer of Kestrel's code: a person, Claude, Codex or any other agent.

Kestrel puts simplicity, correctness, performance and human comprehension above conventional C++ idiom. **Complexity is itself a defect.** [The coding style's "Plain C++ first"](docs/coding-style.md#plain-c-first) is what the code is held to, and a review that pushes code away from it has done harm.

- Find concrete problems of correctness, lifetime, performance and maintainability.
- Do not ask for a change because a more idiomatic, generic or modern C++ form exists.
- Do not ask for an abstraction, a state or a check to serve a requirement that does not exist yet.
- Do not ask for a movable or copyable resource owner unless the application moves or copies it.
- Prefer explicit, application-level set-up and teardown for application-wide resources.
- Prefer removing an unnecessary state or abstraction to adding machinery that manages it safely.
- Do not recommend templates, concepts, perfect forwarding, type erasure or compile-time programming without a demonstrated need.
- Do not require the type system to prevent every theoretically possible misuse of an internal function.
- Ask of every suggestion whether it adds to what the owner must hold in mind to read the code. If it does, it needs a failure it prevents.
- Report code that is more complicated than its job needs as a finding in its own right.

Classify every finding:

1. **Required:** a concrete correctness defect or a significant risk. Describe the realistic way it fails, with the input or state, and propose the simplest fix that is sufficient.
2. **Recommended:** a real improvement to readability, performance or maintainability.
3. **Optional:** a preference or an alternative.

Optional findings never block acceptance. Where no defect is shown, accept straightforward, understandable code.

## Commits

[Conventional commits](https://www.conventionalcommits.org): `type(scope): summary`. Commit only when the owner asks.

- **Types:** `feat` (something new works), `fix`, `perf` (faster, with numbers in the body), `refactor` (same behaviour), `test`, `docs`, `build` (CMake, presets, toolchain, dependencies), `chore` (anything else that isn't code).
- **Scope:** the module or area touched, in lower case: `base`, `app`, `core`, `grid`, `gpu`, or a docs folder (`notes`, `decisions`). Leave it out when a change has no single home.
- **Summary:** imperative, lower case, no full stop, at most 72 characters: `build(cmake): pass /std:c++23 to the compiler directly`.
- **Body:** what changed and why, for a reader learning from the history; wrapped at 72. Measurements for anything about speed. Name the decision or document it follows.
- **One concern per commit**, each building and passing its tests, so the history reads step by step.
- **Name the issue** in the body's last line when there is one: `Refs #4`, or `Closes #4` for the commit that finishes it.
- **No AI signature.** Never add a `Co-Authored-By` line for an AI, a "Generated with" line, or any other AI attribution to a commit message or a pull request description.

## Review packet (short)

- Outcome and scope; what did not change.
- Relevant decisions and files to read in order.
- One successful data/control path and one failure path.
- Ownership and lifetime changes, if any.
- Tests, measurements, known gaps and rollback.
- Questions/decisions requiring approval.

Maintain the roadmap status and decision log only with owner approval. The first authorized task is the requested repository bootstrap or explicitly selected roadmap step; it does not authorize the entire rewrite.
