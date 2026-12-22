# Claude Code in this repository

[AGENTS.md](AGENTS.md) holds the project's rules and applies in full. This file adds what is specific to
Claude Code.

## Two reviews before a pull request

Before work reaches the point of a pull request or the owner's review packet, it goes through two rounds,
in this order, after step 4 (Verify) of the work protocol in AGENTS.md. The owner then receives work that
has already been simplified and independently checked.

### Round 1: Claude's own review, with the `simplify` and `code-review` skills on Opus 5.5

Both skills run on the Opus 5.5 model, `simplify` first, so that `code-review` reads the code as it will
be submitted.

1. Run the `simplify` skill on the change. It looks for reuse, simplification, efficiency and code at
   the wrong level, and applies what it finds. It does not hunt for bugs. Point it at "Plain C++ first"
   in docs/coding-style.md: code more complicated than its job needs is what it is looking for.
2. Run the `code-review` skill on the result. It looks for correctness bugs and broken rules from
   AGENTS.md, and reports them, classified as AGENTS.md's "Reviewing" section says. Check each finding
   against the code, then fix what holds.
3. Keep every change inside the approved scope. Anything larger is a question for the owner.
4. Build and run the checks again after either skill has led to a change, and format.

### Round 2: the final round, by GPT through Codex

1. **Run it read-only**, on the result of round 1. Use the Codex plugin's review of the working tree or
   branch. For work that Git cannot diff, such as files not yet tracked, use the plugin's `task` command
   without `--write` and a written brief. Never give Codex write access for a review.
2. **Brief it with the sources, not the conclusion.** Name the policy documents, the roadmap step or
   approved scope, and the files to review. Tell it to review as AGENTS.md's "Reviewing" section says
   and to classify each finding as Required, Recommended or Optional. Ask for file and line, the
   realistic failure, the simplest sufficient fix, and what was run against what was only read. Do not
   tell it what you think of the change.
3. **Leave the model alone.** Codex uses the model and reasoning effort in the owner's own Codex
   settings. Name another only when the owner asks.
4. **Check every finding against the code yourself.** A finding is a claim, not a fact. Reproduce it or
   read the lines it cites before repeating it.
5. Fix what holds and falls inside the approved scope, then build and run the checks again. Bring
   anything larger to the owner as a question.

### Acting on findings

A fix is held to "Plain C++ first" like any other code. Fix a Required finding with the simplest change
that is sufficient. Before fixing anything else, ask whether the fix makes the code harder to read; if it
does, leave the code as it is and report the finding to the owner with that reason. A review round must
never leave the code more complicated than it found it without the owner seeing why.

### What the owner is told

The review packet or pull request description says what each round changed, lists each Codex finding
with whether it holds and what was done about it, and says so plainly when a round found nothing.

The Codex round sends the repository's files to OpenAI under the owner's sign-in. Do not include anything
from outside this repository in the brief, and never V1's proprietary test models.

If a round cannot run (the model or skill is unavailable, Codex is not installed, not signed in or
fails), say so and carry on. A missing round does not block the owner's review, and is never reported as
a clean one.
