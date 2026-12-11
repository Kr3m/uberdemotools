# uberdemotools prompt instructions

How to write prompts for Claude Code on uberdemotools. The agent reads this file too.

## 1. What a prompt never needs
"Read CLAUDE.md first", the branch, "build, test, lint", "commit, don't push", "update the docs / notes", the security review steps, the compatibility checklist. `CLAUDE.md` makes these mandatory. **Do** name the area (GUI, build, library, command-line tools, viewer) so the agent opens the right notes.

## 2. Header switches
| Switch | Values | Meaning |
|---|---|---|
| `Mode:` | `full` / `light` / `read-only` | full workflow / without the security review and the compatibility check / no changes |
| `Plan:` | `go` / `first` | work straight through / post a plan and wait |
| `Commit:` | `yes` / `no` | commit when green / stop before committing |

| The task… | Mode | Plan |
|---|---|---|
| adds or changes a boundary (the API, command-line options, demo and JSON output, config options, outside calls) | full | first |
| changes core rules (demo parsing, cutting, protocol conversion, stats) | full | first |
| adds behaviour inside an existing surface | full | go |
| fixes a bug with no new inputs or formats | light | go |
| changes visuals, layout, wording, ordering | light | go |
| docs only | light | go |
| a question | read-only | — |

When in doubt, use `full`.

## 3. Anatomy
```
Mode: …
Plan: …
Commit: …        (only when "no")

<goal in one sentence: area + outcome>.

## Why                     1–3 lines: the problem and who has it
## What it should do       numbered, from the user's / player's side, with edge cases
## Must not change         contracts and behaviour that must survive (become regression checks)
## Decisions already made  permissions, defaults, limits, platforms, accepted risks
## Open questions          what to ask you, or "decide the rest and list the decisions"
## Where to look           hints, exact error messages, logs, screenshots with one line each
## Done when               checks you can verify yourself
```
Only the goal line is required. Describe behaviour, not code. Edge cases worth listing: truncated and corrupted demos, several gamestates, each protocol and mod, batches with several threads, Windows and Linux, old config files.

## 4. Templates

### New feature
```
Mode: full
Plan: first

<goal>.

## Why
## What it should do
1.
## Must not change
-
## Decisions already made
-
## Open questions
- <…>, or: Decide anything else yourself and list the decisions in the handover.
## Done when
-
```

### Bug fix
```
Mode: light

Fix <area>: <symptom>.

- Steps: 1. … 2. …
- Expected: …
- Actual: … (exact error text, log or crash output)
- Since: <commit / version / unknown>
- Environment: <platform, version, configuration>
- Keep: …

Find the cause before changing anything, explain it in the handover, and add a test (or a manual check) that fails without the fix.
```
(Use `full` if the bug involves permissions, untrusted input, leaking data, crashes from outside input, or stored data.)

### Visual / UI / HUD tweak
```
Mode: light

<Change> in <screen / page / menu / HUD element>.

- Now: … / Wanted: … / Keep: …
- Check at: 800x600, 1024x768, a high-DPI display; Linux and Windows.
```

### New surface (endpoint, command, cvar, flag, API function, message)
```
Mode: full
Plan: first

Add <surface> to <area>.
## What it should do
1. Name, arguments and defaults; who may use it. 2. Output / effect. 3. Errors and limits.
## Must not change
- Existing <surfaces / message formats / names>; <consumers that depend on them>.
```

### Format or compatibility change (schema, file format, protocol, config)
```
Mode: full
Plan: first

Change <format> to <what>.
## What it should do
1. New data: … 2. Old data: loads how? 3. Older versions meeting new data: …
## Must not change
- <existing saves / demos / clients / servers / scripts that must keep working>
## Done when
- An old sample round-trips; …
```

### Integration change (outside service, library, engine feature)
```
Mode: full
Plan: first

<Change> in the <service / library> integration.
## What it should do
1. Trigger → what is sent / received. 2. Unconfigured or down: <behaviour; never lose local work>.
## Must not change
- <…>
## Done when
- …; any setup steps listed in the handover.
```

### Data repair or migration tool
```
Mode: light   (full if it adds formats or settings)
Plan: first

Add a tool that <fixes what> for <which data>.
- Matching rule: …
- Safe to run twice, with a dry run printing exactly what would change, and counts.
- Never: …
- Ambiguous cases are reported, not guessed.
```

### Refactor
```
Mode: light

Refactor <area>: <goal>. No behaviour change: existing tests and manual checks pass unchanged (add tests first where coverage is thin). Update the notes to name the one place each rule now lives.
```

### Dependency / security update
```
Mode: full

Run the dependency part of the security review now: compare the vendored code (Dear ImGui, NanoVG, stb, the GLFW header) with the latest releases and their security fixes. Fix what applies.
```

### Investigation
```
Mode: read-only

In <area>, answer with exact files and functions:
1. …
Then say what you would change to <goal>.
```

### Follow-ups
| You want | Send |
|---|---|
| Adjust without committing | `Commit: no` + "Follow-up to the previous change: … Update the tests for it." |
| Commit after review | `Commit it.` |
| A missed file | `<file> is not in the commit; amend it to include it.` |
| Undo | `Revert the last commit and tell me what it undid.` |
| Merge conflict | `Merging <a> into <b> conflicted. Resolve in favour of <side>, keep <…>, verify, stop before committing.` |
| After a context summary | `Continue where you left off. Re-read the notes for <area> first.` |

## 5. Answering a plan
`Go.` / `Go, with these changes: …` / `Answers: 1. … Then go.` / `Stop: <why>. Instead …`.
Before saying go, check: boundary changes and compatibility, anything stored, anything sent outside, answers that contradict each other, "mark done then do" logic that loses work on failure, state that outlives its scope, and heavy new dependencies.

## 6. Before you send
- [ ] Switches fit the task.
- [ ] Goal names area + outcome.
- [ ] Behaviour from the user's side, with edge cases.
- [ ] Contracts under Must not change.
- [ ] Permissions, platforms and defaults decided or asked.
- [ ] Bugs include the exact error and environment.
- [ ] No standing rules repeated.

## 7. Prompt for Claude chat: rough idea → prompt
```
You write implementation prompts for Claude Code working on uberdemotools, Quake 3, Quake Live and RtCW demo tools: a C++11 library with a C89 API, command-line tools, a viewer and a GUI, for Windows and Linux. The project's CLAUDE.md already holds the standing rules (branch, build, tests, lint, security review, compatibility checklist, docs, notes, commit): never repeat them.

Turn my idea into a prompt: header `Mode:` (full for anything that adds or changes a surface, a stored or exchanged format, permissions, input from outside, or an outside call, or that touches demo parsing, cutting, conversion or stats; light for bug fixes, visuals, wording, docs) and `Plan: first` for full tasks that add a boundary change; a one-sentence goal naming the area and outcome; then, only where they have content: Why / What it should do (numbered, user's side, with edge cases) / Must not change / Decisions already made / Open questions / Where to look / Done when.

Describe behaviour, not code; don't invent file or function names; put real open choices under Open questions; keep it under 400 words.

My idea:
<paste here>
```
