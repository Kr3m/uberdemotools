# Claude Code project setup kit

A way of working with Claude Code that fits any kind of project: a web app, desktop or mobile software, a command-line tool, a library, firmware, a data pipeline, a game or a game mod (a Quake 3 mod, say). It has four parts: a lean `CLAUDE.md`, per-area notes, a few task switches, and a fixed workflow with prompt templates.

To use it, put this file in the project as `claude-notes/setup-kit.md`, and paste the setup prompt from section 4 into Claude Code. The agent inspects the project, fits everything to it, and asks you what it can't work out.

---

## 1. What this setup is and why

### The problems it solves
These were found by reviewing about 200 prompts from a real project:
1. **The instructions file had grown to 115 KB (about 29,000 tokens).** Claude Code loads `CLAUDE.md` in full at the start of every session, so every task began with much of its context already used, and long sessions ran out partway through.
2. **Most of that file described work already finished,** in step-by-step detail that only matters when someone changes that part again.
3. **Every prompt repeated the same boilerplate:** read the instructions, build, test, commit, update the docs. There was also a long "skip the security and backup steps this time" phrase, used about half the time.
4. **Small recurring slips:** a new file left out of a commit; "stop before committing" asked for in different words each time.

### The design
| Piece | Holds | Loaded |
|---|---|---|
| `CLAUDE.md` (lean: aim for 10–20 KB) | Workflow, task switches, rules that apply everywhere, must-not-break rules, a one-line-per-area **Area index** | Automatically, every session |
| `claude-notes/<area>.md` | The detail of each part of the project: where each rule lives, invariants, how it is verified, gotchas | Read by the agent before it changes that area |
| `claude-notes/prompt-instructions.md` | How prompts are written and read, with templates | When writing a prompt, or when the agent is unsure what one means |
| `claude-notes/CLAUDE.backup-<date>.md` | The old `CLAUDE.md`, untouched | Never (kept for safety) |
| The prompt | Only what is new: goal, behaviour, limits, decisions | Per task |

An **area** is any part of the project worth its own notes: a module, a subsystem, a feature, a file format, an integration, a build target. For a Quake 3 mod, areas might be `game` (server logic), `cgame` (client effects and HUD), `ui` (menus), weapons, game modes, bots, network protocol and demos, and the build.

`CLAUDE.md` and `claude-notes/` can be committed (shared with the team) or kept out of version control (private notes). Decide per project; if they stay out, also exclude them from any packaging step (release archives, container images, installers).

### Task switches (first lines of every prompt)
| Switch | Values (default first) | Meaning |
|---|---|---|
| `Mode:` | `full` / `light` / `read-only` | **full**: the whole workflow, including the security review and the persistence and compatibility check. **light**: the same without those two steps; the agent must stop and ask for `full` if the work turns out to add a **boundary change** (defined below). **read-only**: no changes; the answer names files and functions. |
| `Plan:` | `go` / `first` | **first**: the agent inspects, posts a plan, and waits for your answer. |
| `Commit:` | `yes` / `no` | **no**: build and verify, then stop with a proposed commit message. |

A **boundary change** is anything that adds or changes:
- what the project exposes or accepts: a public API or function, an endpoint, a command, a console command, a CLI flag, a message or network-protocol field, a plugin or mod hook;
- anything stored or exchanged as data: a database table or column, a file or save format, a config option, a settings key, a demo or replay format;
- who may do what: permissions, roles, trust between client and server;
- secrets, uploads or downloads, or any input read from the network or from files;
- calls to outside services or programs.

### The workflow (10 steps, in `CLAUDE.md`)
1. **Inspect:** check the version-control state, read the notes for each area the change touches, and reuse the code that already owns each rule.
2. **Touchpoints:** a project-specific list of "if you add X, you also do Y".
3. **Implement.**
4. **Verify the behaviour:** automated tests, plus a regression test for every security rule. Where there are none, the area's manual checks.
5. **Security and robustness review** (full mode only).
6. **Persistence and compatibility check** (full mode only): stored data, formats, versions, migrations, backward compatibility.
7. **Docs.**
8. **Notes:** update `CLAUDE.md` and the area's notes file.
9. **Final check:** build, tests and lint pass; commit; afterwards the working tree must be clean, so no file is left out.
10. **Handover:** what changed, the commit, the verification results, decisions taken, and what a person still has to do (manual tests, release steps, config to set, data to migrate).

### Rules for keeping the notes small
- **Record:** invariants, the one place each rule lives (`file` / `function` / `module`), how it is verified, decisions (`decision YYYY-MM-DD`, with the risk accepted), and gotchas that cost real time.
- **Leave out:** step-by-step narration, history ("now", "no longer"; version control keeps it), and measurements unless they are the rule.
- **Edit in place** rather than appending; delete statements a change made false.
- Detail goes in `claude-notes/<area>.md`. `CLAUDE.md` gets one Area index row per area, plus only rules that apply everywhere.

### What to check in an agent's plan
These were all caught in real plans, and each has a general form:
- **"Record it as done, then do it"** (for example: insert a "sent" row, then send the message) loses the work for good if the action fails. Track a status (pending / done / failed) with retries, and keep the duplicate check.
- **History that a restore or a reset can erase:** logs, audit trails, statistics. Decide explicitly whether a restore merges or replaces them.
- **State that outlives its scope:** global or static variables in long-running processes, persistent workers, game servers between maps or rounds, plugins that are reloaded. Reset it explicitly, in every exit path.
- **Answers that contradict each other** across the plan's questions.
- **Rigid validation** where a rule would do (an exact count instead of padding or adapting).
- **Heavy new dependencies** for an optional feature: they slow builds and grow releases, so defer them.
- **Expensive per-step work** that could run once at the end (regenerating a manual, re-recording media, full rebuilds of assets).
- **Compatibility:** a change to a stored format, network message, config name or public function that breaks existing users, saves, demos, servers or clients.

---

## 2. Fitting it to the kind of project

The setup prompt asks the agent to fill this in for your project. Use the table as a starting point.

| Kind of project | Surfaces (what is exposed or accepted) | Stored data and compatibility | Verification | Security and robustness focus |
|---|---|---|---|---|
| Web app / service | Pages, HTTP/API endpoints, admin screens, webhooks, jobs | Database schema and migrations, settings, uploads, backups, exports, API contracts | Automated tests, browser screenshots at desktop and phone widths | Authorization, injection, XSS, CSRF / CORS, rate limits, secrets, dependencies |
| Desktop / mobile app | Windows and screens, menus, file associations, plugin APIs, IPC | Settings files, documents and their formats, local databases, upgrade paths | Unit / UI tests, manual run-through on each supported OS / device | Untrusted files, updates and signing, permissions, crash safety |
| Command-line tool | Commands, flags, exit codes, stdin/stdout formats | Config files, caches, output formats scripts rely on | Tests, sample runs with expected output | Path and shell injection, untrusted input files, safe defaults |
| Library / SDK | Public functions, types, error behaviour | Serialised formats, semantic versioning, deprecations | Unit tests, examples that compile and run, API diff | Input validation, memory safety, no surprising I/O |
| Game / game mod (e.g. Quake 3) | Console commands, cvars (including server info and system info), client commands sent to the server, game modes, menus, HUD, the network protocol, entity keys read from maps | Save and config files, demo / replay compatibility, network compatibility between client and server versions, stats files, map compatibility | Build every module and platform target (e.g. the game / cgame / ui modules as native libraries and QVMs), a local listen server, a bot match, a dedicated server with a separate client, playing back an existing demo | Untrusted client commands and network input, buffer and string overflows, format strings, cvar abuse, server ↔ client trust, crash-free handling of bad maps |
| Embedded / firmware | Hardware interfaces, commands, protocols | Flash and EEPROM layout, firmware upgrade paths | Unit tests on the host, hardware-in-the-loop or manual bench checks | Memory safety, watchdogs, untrusted input on buses and radios |
| Data / ML pipeline | Inputs, outputs, schedules, CLIs | Schemas, data versions, model artefacts, reproducibility | Tests on sample data, comparisons with known results | Data leaks, secrets, untrusted data and model files |

**Projects without automated tests** (common for mods, games and firmware): each area's notes file gets a short **manual checks** list, for example "start a listen server on q3dm17, add 3 bots, frag once with each weapon, check the scoreboard, record and play back a demo". At step 4 the agent builds everything and runs what it can. The handover then lists the checks a person still has to do.

---

## 3. Big multi-feature requests

For a batch of features, use one master prompt with `Mode: full`, `Plan: first`, and these instructions:
- Build one feature at a time, in a fixed order, **one commit per feature**, each with its own verification, review, docs and notes.
- After each commit, post the handover and continue. If context runs low, stop **right after a commit** and name the next feature.
- New session: "Continue the <name> plan from feature N. Re-read the notes for the areas it touches first."
- Anything automatic or behaviour-changing is **off by default**, controlled by one setting each (an admin toggle, a config option, a cvar, a flag), checked when it runs, with a dry-run or preview where it acts on data, and safe to run twice.
- Put a **foundation feature first** (for example a settings mechanism or a logging facility) that the later features plug into.
- Answer the plan with: `Answers: 1. … 2. … Changes to the plan: A. … Then go, starting with feature 1.`

---

## 4. Setup prompt

Paste this into Claude Code in the project, with this file saved as `claude-notes/setup-kit.md`:

````markdown
Mode: full
Plan: first

Set up the Claude Code working system described in `claude-notes/setup-kit.md` for this project.

1. Inspect the project: languages, build system and targets (platforms, architectures, modules), how to build, test, lint and run it, how it is released or deployed, the docs, version control (branches, remotes, CI), any existing `CLAUDE.md`, `AGENTS.md`, `.cursorrules`, `CONTRIBUTING` or README notes, and any folders that look like read-only references (upstream code, vendored libraries, original game source).
2. Decide which kind of project this is (section 2 of the kit), and fill in its surfaces, stored data and compatibility concerns, verification and security focus for this project specifically.
3. If a `CLAUDE.md` exists: copy it unchanged to `claude-notes/CLAUDE.backup-<today>.md`. Move every area-specific section **word for word** into `claude-notes/<area>.md` files (long single-line bullets may be split into sub-bullets at their bold headings: line breaks only, no wording changes). Rewrite `CLAUDE.md` from the template in section 5, keeping the rules that apply everywhere and one Area index row per area. Then write a small script that checks every backticked name in the old file still appears in the new `CLAUDE.md` or a notes file; list any that don't. Report the old and new sizes.
4. If there is no `CLAUDE.md`: create one from the template in section 5, filled in from what you found. Create one short notes file per major area (purpose, where its rules live, invariants, how to verify it, manual checks if there are no tests).
5. Create `claude-notes/prompt-instructions.md` from section 6, with the areas, surfaces, compatibility contracts and examples replaced by this project's own.
6. Fit the touchpoints (workflow step 2), the security and robustness review (step 5) and the persistence and compatibility check (step 6) to this project. Drop what doesn't apply, and say which items you dropped.
7. In the plan, propose: the area list and notes file names; the build / test / lint / run commands (or the manual checks where there are none); whether `CLAUDE.md` and `claude-notes/` should be committed or kept out of version control (and out of packaging); and the version-control rules. Ask me about anything you can't infer, such as the branching model, who releases, whether to push, and which platforms must keep working.

After I answer: create the files, and commit only what should be committed. Hand over with the file list and sizes.
````

---

## 5. `CLAUDE.md` template

Placeholders are in `<angle brackets>`. Drop any line that doesn't apply.

````markdown
# CLAUDE.md — <Project name>

This file holds the rules every task needs. The detail of each area lives in `claude-notes/<area>.md`: **before changing an area, read its notes file** (see **Area index**). <The previous version of this file is `claude-notes/CLAUDE.backup-<date>.md`.>

## Workflow
Always read `CLAUDE.md` before starting work, and update `CLAUDE.md` and the area's notes file after changes<, even though they are not in version control>.

### Task header
A prompt starts with up to three switches; if one is missing, use the default (listed first). The prompt format is in `claude-notes/prompt-instructions.md`.
- `Mode: full` | `light` | `read-only`. **full** runs every step below. **light** skips steps 5 and 6, and never covers a **boundary change**: anything that adds or changes what the project exposes or accepts (<this project's surfaces: e.g. API, commands, cvars, protocol messages, CLI flags>), stored or exchanged data (<e.g. schema, file / save / demo formats, config options>), permissions or trust, secrets, network or file input, or calls to outside services or programs. If one turns out to be needed, stop before writing it and ask for `Mode: full`. **read-only** means no changes and no commits; answer with exact files and functions.
- `Plan: go` | `first`: with `first`, finish step 1, then post the plan (files, boundary changes, verification, notes affected, open questions) and stop until the user answers.
- `Commit: yes` | `no`: with `no`, build and verify, then stop with the change uncommitted and a proposed commit message.

### Workflow steps
1. **Inspect.** Check the version-control state (see Version control). Read the notes for every area the change touches, and reuse the code that already owns each rule; never write a second copy of a rule. If the prompt contradicts a rule here, or leaves open a choice that would be expensive to undo (stored formats, public interfaces, compatibility, deleting data), ask; otherwise decide, and name the decision in the handover.
2. **Touchpoints.** Each item the change adds brings work of its own:
   - <new stored data / format / config option> → **Persistence and compatibility check**, <migration or versioning rule>;
   - <new public surface: endpoint / command / cvar / function / message> → <naming rules, permission or trust check, input limits, docs of the contract>;
   - <user-visible text or UI> → <escaping / localisation / layout rules>, <visual check: screenshots, in-game test>;
   - <new setting or env var> → <where settings are defined and documented, defaults>;
   - <outside call (network, process, file)> → timeouts, size limits, failure handling, a no-op when unconfigured, secrets never logged;
   - <new build target / platform / module> → <build scripts, CI>.
3. **Implement** within the rules below and the area notes.
4. **Verify the behaviour.** `<test command>` with new tests for the change (normal case, refusals, edge cases). Every security rule gets a regression test<, in `<security tests folder>`>. <Where there are no automated tests: run the area's manual checks you can run, and list the rest in the handover.>
5. **Security and robustness review** (full). Check: (1) **trust**: every action that needs permission checks it where the action runs, not only where it is shown; <client input is never trusted by the server>; no access to other users' or hidden data; (2) **input**: everything from the network, files, users, maps or plugins is length- and range-checked; no injection into <SQL / shell / format strings / scripts / markup>; <buffers and string copies are bounded>; (3) **output**: user-controlled text is escaped for where it is shown; (4) **secrets**: never in logs, output, saved files or crash reports; (5) **failure**: bad input or a failing dependency can't crash or hang the program, or corrupt stored data; (6) **dependencies**: `<dependency audit command>` and the security releases of <runtime / engine / framework>; fix what applies. Record the review in the commit message ("Security review: …") <and in `<security doc>`>.
6. **Persistence and compatibility check** (full): the checklist below.
7. **Docs.** <README, docs folder, changelog, man pages, in-game help, etc.>
8. **Notes.** Update `CLAUDE.md` and the area's notes file (see **Keeping the notes useful**).
9. **Final check.** `<build command>` <for every target>, `<test command>` and `<lint / format command>` pass. Commit; afterwards the working tree must be clean (`git status --short` empty), so no file is left out.
10. **Hand over** in a few lines: what changed; the commit and its title; the verification results (and the manual checks still to do); decisions and open points; what a person must do next (release steps, config, data migration, server or client updates); the notes you changed.

### Keeping the notes useful
`CLAUDE.md` is loaded into every session, so keep it to rules that apply to every task plus one index line per area; everything else goes in `claude-notes/<area>.md`.
- **Record:** invariants, the one place each rule lives (`file` / `function`), how it is verified, decisions (`decision YYYY-MM-DD`, with the accepted risk), and gotchas that cost real time.
- **Leave out:** step-by-step narration, history ("now", "no longer", "used to"; version control keeps it, except "don't reintroduce X"), and measurements unless they are the rule.
- **Edit in place:** change the existing bullet rather than appending; remove statements the change made false and rules for code that is gone.
- **New area:** create `claude-notes/<area>.md` and add one row to the **Area index**. A rule only goes into `CLAUDE.md` itself when it applies everywhere.

## Project
<One or two sentences: what it is, who uses it, how it is distributed or deployed, which platforms must keep working.>
- **References:** <upstream code, specs, original source, vendored code; say which folders must never be modified>.
- **Version control:** <working branch; when to switch; commit command and message style; push rules; who merges and releases>.
- **Documentation:** <files and what each covers>. Docs change in the same commit as the code.

## Build and tools
- <languages and versions, compilers / toolchains, engine or framework, key libraries>.
- **Build:** `<build command(s)>`, <targets and platforms>, <output locations>.
- **Run locally:** <how to run it: dev server / app / CLI / listen server with bots>.
- **Test and lint:** `<test command>`, `<lint / format command>`. <Test data rules; fake outside services.>
- **Visual / manual checks:** <screenshots at given sizes / in-game checks / device checks>.
- **Release / deploy:** <how it ships; gotchas>. Details: `claude-notes/<release>.md`.
- **Configuration:** <where settings and options are defined, defaults, how they are documented>.

## Rules that apply everywhere
- <Code layout: where each kind of code lives.>
- <Naming and style rules not enforced by the linter.>
- <Error handling and logging rules.>
- <Compatibility promises: supported platforms, versions, protocols, file formats.>
- <Concurrency / lifecycle rules: long-running processes, reloads, per-map or per-request state.>
- **Persistence and compatibility checklist** (anything that adds or changes stored or exchanged data):
  1. <register / version the format: schema migration, file format version, protocol version, save-game version>;
  2. old data still loads, with defaults for what it lacks; new data either works with older versions or is refused by them cleanly;
  3. <backups, exports, imports, sync> carry it, or the docs say why not;
  4. tests (or manual checks) round-trip it: write → read back → compare, including old-version samples;
  5. the docs describe the format change and any upgrade step.

## Must not break
- <Rule>: <one or two lines, where it lives, how it is verified>.

## Area index
Read the notes file before changing the area.

| Area | Main files / entry points | Notes |
|---|---|---|
| <area> | <files> | `<area>.md` |
| How prompts are written and read | | `prompt-instructions.md` |
````

---

## 6. `claude-notes/prompt-instructions.md` template

Replace the examples in `<angle brackets>` with the project's own areas, surfaces and contracts.

````markdown
# <Project> prompt instructions

How to write prompts for Claude Code on <Project>. The agent reads this file too.

## 1. What a prompt never needs
"Read CLAUDE.md first", the branch, "build, test, lint", "commit, don't push", "update the docs / notes", the security review steps, the compatibility checklist. `CLAUDE.md` makes these mandatory. **Do** name the area (<areas from the Area index>) so the agent opens the right notes.

## 2. Header switches
| Switch | Values | Meaning |
|---|---|---|
| `Mode:` | `full` / `light` / `read-only` | full workflow / without the security review and the compatibility check / no changes |
| `Plan:` | `go` / `first` | work straight through / post a plan and wait |
| `Commit:` | `yes` / `no` | commit when green / stop before committing |

| The task… | Mode | Plan |
|---|---|---|
| adds or changes a boundary (<surfaces, stored formats, protocol, config options, permissions, outside calls>) | full | first |
| changes core rules (<e.g. scoring, physics, pricing, permissions>) | full | first |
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

<On `<branch>`,> <goal in one sentence: area + outcome>.

## Why                     1–3 lines: the problem and who has it
## What it should do       numbered, from the user's / player's side, with edge cases
## Must not change         contracts and behaviour that must survive (become regression checks)
## Decisions already made  permissions, defaults, limits, platforms, accepted risks
## Open questions          what to ask you, or "decide the rest and list the decisions"
## Where to look           hints, exact error messages, logs, screenshots with one line each
## Done when               checks you can verify yourself
```
Only the goal line is required. Describe behaviour, not code. Edge cases worth listing: <project-specific: empty / maximum values, offline or unconfigured services, old saves / demos / data, each platform, each role, small screens, mid-game reconnects>.

## 4. Templates

### New feature
```
Mode: full
Plan: first

<On `<branch>`,> <goal>.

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
- Check at: <sizes / resolutions / platforms / aspect ratios>.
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

Run the dependency part of the security review now: <audit commands> and the security releases of <runtime / engine / framework>. Fix what applies.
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
You write implementation prompts for Claude Code working on <Project>, <one-line description: kind of project, languages, platforms>. The project's CLAUDE.md already holds the standing rules (branch, build, tests, lint, security review, compatibility checklist, docs, notes, commit): never repeat them.

Turn my idea into a prompt: header `Mode:` (full for anything that adds or changes a surface, a stored or exchanged format, permissions, input from outside, or an outside call, or that touches <core rules>; light for bug fixes, visuals, wording, docs) and `Plan: first` for full tasks that add a boundary change; a one-sentence goal naming the area and outcome; then, only where they have content: Why / What it should do (numbered, user's side, with edge cases) / Must not change / Decisions already made / Open questions / Where to look / Done when.

Describe behaviour, not code; don't invent file or function names; put real open choices under Open questions; keep it under 400 words.

My idea:
<paste here>
```
````

---

## 7. Checklist after setup

- [ ] `CLAUDE.md` is roughly 10–20 KB, and every area in the Area index has a notes file.
- [ ] If there was an old `CLAUDE.md`, it is in `claude-notes/CLAUDE.backup-<date>.md`, and the name check found nothing missing.
- [ ] The build, test and lint commands (or the manual checks) in `CLAUDE.md` actually work.
- [ ] `claude-notes/` is either committed on purpose, or kept out of version control and packaging.
- [ ] `prompt-instructions.md` uses this project's areas, surfaces and compatibility contracts.
- [ ] Try one small `Mode: light` task, and one `Mode: full` + `Plan: first` task. Check that the handover lists the verification results, the manual checks still to do, decisions and next steps.
