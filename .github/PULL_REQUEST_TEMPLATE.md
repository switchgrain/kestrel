<!-- Title: a conventional-commit summary, as in AGENTS.md: `type(scope): summary`.
     This description is the review packet. Delete a section's comment when you fill it in; write
     "none" where a section does not apply, so the reader knows it was considered.
     No AI signature or "Generated with" line. -->

## Outcome and scope

<!-- The one observable outcome, and the roadmap phase or issue it belongs to (Refs #N / Closes #N). -->

**Did not change:**

## Read in this order

<!-- The files that matter, first to last, with one line on each. Name the decisions and policy
     sections the change follows. -->

1.

## How it works

**A successful path:**

**A failure path:**

<!-- Follow real data or control through the code, with file references. -->

## Ownership and lifetime

<!-- Anything that now crosses a thread, frame, device, process or callback boundary: who owns it,
     who keeps it alive and until when, and what invalidates it. -->

## Verification

<!-- The exact commands and their results. Name every skip. A skipped check is not a passed one. -->

| Command | Result |
| --- | --- |
| `task test` | |
| `task test PRESET=release` | |
| `task test PRESET=asan` | |
| `task format:check` | |
| `task tidy` | |

**Compared against V1 or an independent reference:**

**Measurements:**

## Review rounds

<!-- See CLAUDE.md. Say which model ran each round, or that a round could not run. -->

**Round 1, simplify and code-review:** what each changed or found.

**Round 2, Codex:**

| Finding | Holds? | What was done |
| --- | --- | --- |
| | | |

## Deviations, gaps and risk

<!-- Differences from the policy documents or from V1, unfinished behaviour, and what could still
     be wrong. -->

## Rollback

<!-- How to reverse this change. -->

## For the owner to decide

<!-- Questions and approvals needed. The change is not accepted until the owner says so. -->

- [ ]
