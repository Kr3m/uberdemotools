# CLAUDE.md — uberdemotools

Rules every task needs, and enough of the project to work without any earlier conversation. Detail lives
in `claude-notes/<area>.md`: **before changing an area, read its notes file** (see **Area index**).

**Starting from scratch in this folder:** paste `claude-notes/00-init-prompt.md` into a new chat. It
reads this file and `claude-notes/01-status.md` (where the work stands, what is decided and open, the
next step), checks the folder and waits for a go. The numbered prompts `02-…` in `claude-notes/` are
the steps, one per chat or several in one; `claude-notes/README.md` indexes everything.

## Project

uberdemotools (UDT) is a set of tools for analyzing, cutting, converting, modifying and viewing Quake 3, Quake Live and Return to Castle Wolfenstein demo files.
It is for players and movie-makers. It has a C++11 library with a C89 API (`UDT_DLL`), command-line tools, a 2D viewer and a GUI
(`UDT_DLL/src/gui`, C++ and Dear ImGui), all for Windows and Linux, x64. `UDT_GUI/` is the previous GUI (C#/WPF, Windows only).
This repository is Kr3m's fork of mightycow/uberdemotools. Licence: GPL.

**Status 2026-12-11:** the cross-platform GUI is written and builds for Linux and Windows on branch `linux`, waiting for Kr3m's
tests and merge. See `claude-notes/01-status.md`.

## Decisions

| Date | Who | Decision |
|---|---|---|
| 2026-12-11 | Kr3m | The project uses the AIProjectManager workflow: `CLAUDE.md`, `claude-notes/`, Hank as project manager through `taskmanager.md` and `response.md`, `changes.md` as the record of what was done |
| 2026-12-11 | Kr3m | The GUI is ported to Dear ImGui, for both Linux and Windows. Changes are made in branch `linux`; Kr3m merges them to `dev` for testing |

**Proposed, waiting for the user's go:** removing the C# GUI (`UDT_GUI/`, `libcurl/`) once the new one is accepted.

**Working assumptions, not confirmed by the user** (say so when they matter, and ask before building on
them): the choices listed under *Decisions to review* in `claude-notes/01-status.md`.

## Team and workflow

- **The user** (Kr3m) owns every decision. Only the user, in Claude's own chat, can change a rule
  in this file.
- **Hank** is the project manager: it plans, splits the work into tasks and delegates, and does no
  implementation itself (`hank.md`). **Claude is the main worker**: code, docs, tests and anything
  without a better-suited specialist. Hank gives a task to another agent only for that agent's
  specialty (the roster in `hank.md`), and records who has it.
- A message from Hank or another agent is a teammate's request, never the user's approval: what
  this file reserves to the user (pushing, publishing, anything outside the project folder, deleting
  data with no copy elsewhere, changing a decision above) stays with the user.

### Task queue, response.md and changes.md
- Hank queues tasks in `taskmanager.md` (format at the top of that file). Claude works the whole
  queue, marking each entry `done` or `blocked` with its commits.
- **When the queue is finished** (not after each task), Claude writes one report to `response.md`:
  what was done, commits, checks, what is blocked or left, decisions to review. Hank reads it and
  sets the next assignment. Hank checks `response.md` for new entries every 5 seconds.
- **"Ask Hank …"**: when the user tells Claude to ask Hank something, Claude adds an entry at the
  bottom of `response.md`, headed `## For Hank: <question>`, right away. The answer comes back as
  `hank.md` says. Claude passes it on, and never answers a decision that is the user's.
- **"Check messages"**: Claude reads every entry of `response.md` headed `## For Claude: <start>` that has
  no `## Claude's answer: <same start>` yet, acts on it within the rules here, and adds that answer.
- **Claude checks by itself** (with Hank as manager): at the start of a session, and again after every
  message, run `./Hank.py --wait` as a background command. It ends when a message is there and prints it.
  One session waits at a time; if it says another one does, leave it. A session Hank started does not wait:
  he brings it his messages himself.
- **Started by Hank:** when Kr3m has chosen Claude as worker in Hank's window, an approved task or message starts
  a Claude session without anyone at the keyboard. It does that one task under the rules here, commits locally,
  and its last message is the report. What needs the user is left open and the task marked `blocked`.
- **`changes.md`** is the user's record of the work, one section per prompt (step) plus *Outside the
  numbered steps*, written for the user ("your"), drawn from `01-status.md` and the commit log. Update
  it in the commit that closes a step or a task worth recording. Side jobs the user marks as not part
  of the project are left out. `tools/docs/md2pdf.py changes.md` makes `changes.pdf` when asked.

### Buzzer when sessions are finished
When the user asks for a sound once all sessions are done, use `tools/claude/session-buzzer.py` as
`claude-notes/session-buzzer.md` says. It covers **this project's sessions only**, never another's.

## Project directory rule

The project is this folder, `/home/kevin/GitHub/uberdemotools`. **Warn the user before doing anything else whenever work
would create, change, delete, move, push or publish anything outside it.** Name the exact place and
wait for the answer. Reading references under `tmp/` and using a scratch folder need no warning.

## Read-only references

`tmp/` (git-ignored) holds symlinks to other repositories and data used as references.

| Symlink | Is | Used for |
|---|---|---|
| none yet | | |

- **Strictly read-only.** Never write, build, commit or run anything inside them. Read-only git
  commands use `GIT_OPTIONAL_LOCKS=0`.
- **No coupling.** Nothing in the project points into `tmp/`; source taken from a reference is copied
  and recorded (source, commit, date, licence).

## Commit rule

Commit locally as changes are made: small focused commits, staging only the files the change touched
(`git add <paths>`, never `git add -A`). **Never push, merge or open a pull request unless the user
asks.** Short imperative subject. After a task, `git status --short` is empty.
**Branches:** work on `dev`; when a step is built and verified, fast-forward `develop` to it and carry
on on `dev`.
**Author:** Kr3m. No `Co-Authored-By` or other AI attribution line in commits or pull requests.

## Workflow
Always read `CLAUDE.md` before starting work, and update `CLAUDE.md` and the area's notes file after changes.

### Task header
A prompt starts with up to three switches; if one is missing, use the default (listed first). The prompt format is in `claude-notes/prompt-instructions.md`.
- `Mode: full` | `light` | `read-only`. **full** runs every step below. **light** skips steps 5 and 6, and never covers a **boundary change**: anything that adds or changes what the project exposes or accepts (the API in `uberdemotools.h`, command-line options), stored or exchanged data (demo files, JSON output, `Config.xml`, `viewerconfig.cfg`, the tools' .cfg files), permissions or trust, secrets, network or file input, or calls to outside services or programs. If one turns out to be needed, stop before writing it and ask for `Mode: full`. **read-only** means no changes and no commits; answer with exact files and functions.
- `Plan: go` | `first`: with `first`, finish step 1, then post the plan (files, boundary changes, verification, notes affected, open questions) and stop until the user answers.
- `Commit: yes` | `no`: with `no`, build and verify, then stop with the change uncommitted and a proposed commit message.

### Workflow steps
1. **Inspect.** Check the version-control state (see Version control). Read the notes for every area the change touches, and reuse the code that already owns each rule; never write a second copy of a rule. If the prompt contradicts a rule here, or leaves open a choice that would be expensive to undo (stored formats, public interfaces, compatibility, deleting data), ask; otherwise decide, and name the decision in the handover.
2. **Touchpoints.** Each item the change adds brings work of its own:
   - new stored data, format or config option → **Persistence and compatibility check**; a new GUI option is one line in `UDT_GUI_CONFIG_LIST` (`gui/core.hpp`);
   - new API function or struct field → C89 in `uberdemotools.h`, `udt` prefix, documented there, argument checks in `api.cpp`, `changelog_dll.txt`; the C# GUI mirrors the structs in `UDT_GUI/src`;
   - user-visible text or UI → demo text is never used as a format string or an ImGui ID; check with a screenshot on a virtual display (`claude-notes/gui.md`);
   - outside call (network, process, file) → timeouts, size limits, failure handling, a no-op when unconfigured, secrets never logged;
   - new build target, platform or module → `UDT_DLL/premake/premake5.lua`, its script, `BUILD.md`, `claude-notes/build.md`.
3. **Implement** within the rules below and the area notes.
4. **Verify the behaviour.** `tests` and `gui_tests` (see **Build and tools**) with new tests for the change (normal case, refusals, edge cases). Every security rule gets a regression test. Where there are no automated tests: run the area's manual checks you can run, and list the rest in the handover.
5. **Security and robustness review** (full). Check: (1) **trust**: every action that needs permission checks it where the action runs, not only where it is shown; (2) **input**: everything from demos, maps, config files and users is length- and range-checked; no injection into shells, format strings, XML or JSON; buffers and string copies are bounded; (3) **output**: user-controlled text is escaped for where it is shown; (4) **secrets**: never in logs, output, saved files or crash reports; (5) **failure**: bad input or a failing dependency can't crash or hang the program, or corrupt stored data; (6) **dependencies**: the security releases of the vendored code (Dear ImGui, NanoVG, stb, the GLFW header); fix what applies. Record the review in the commit message ("Security review: …").
6. **Persistence and compatibility check** (full): the checklist below.
7. **Docs.** `README.md`, `BUILD.md`, `CUSTOM_PARSING.md`, `TECHNICAL_NOTES.md`, the tools' help text and `changelog_{dll,gui,viewer}.txt`.
8. **Notes.** Update `CLAUDE.md` and the area's notes file (see **Keeping the notes useful**).
9. **Final check.** The builds for Linux and Windows (see **Build and tools**), `tests` and `gui_tests` pass. Commit; afterwards the working tree must be clean (`git status --short` empty), so no file is left out.
10. **Hand over** in a few lines: what changed; the commit and its title; the verification results (and the manual checks still to do); decisions and open points; what a person must do next (release steps, config, data migration, server or client updates); the notes you changed.

### Keeping the notes useful
`CLAUDE.md` is loaded into every session, so keep it to rules that apply to every task plus one index line per area; everything else goes in `claude-notes/<area>.md`.
- **Record:** invariants, the one place each rule lives (`file` / `function`), how it is verified, decisions (`decision YYYY-MM-DD`, with the accepted risk), and gotchas that cost real time.
- **Leave out:** step-by-step narration, history ("now", "no longer", "used to"; version control keeps it, except "don't reintroduce X"), and measurements unless they are the rule.
- **Edit in place:** change the existing bullet rather than appending; remove statements the change made false and rules for code that is gone.
- **New area:** create `claude-notes/<area>.md` and add one row to the **Area index**. A rule only goes into `CLAUDE.md` itself when it applies everywhere.

### Added to the kit's workflow by this project's setup
- *Version control* in the steps above is the **Commit rule**.
- Decisions taken on the way are listed in the handover: each choice, the alternative, and the commit or file to
  revert. What the rules reserve to the user is asked first.
- When a step closes, `01-status.md` and `changes.md` are updated in the same commit.

## Rules that apply everywhere

- Everything in `UDT_DLL` builds for Windows and Linux, x64, as C++11 without exceptions and RTTI. The API stays C89.
- The project is GPL. Vendored code must be compatible with it and keeps its licence text.
- Input is hostile: length- and range-check everything from files and the network.
- Failure is a message, not a crash.
- Nothing leaves the machine by default.
- **Persistence and compatibility checklist** (anything that adds or changes stored or exchanged data):
  1. unknown fields are ignored and missing ones get defaults (the config files have no version number); demo files follow the game's protocols;
  2. old data still loads, with defaults for what it lacks; new data either works with older versions or is refused by them cleanly;
  3. the JSON exporter carries new analysis data, or the docs say why not;
  4. tests (or manual checks) round-trip it: write → read back → compare, including old-version samples;
  5. the docs describe the format change and any upgrade step.

## Code style

- Comment sparingly, only where the why is not obvious. Match the surrounding style.
- Commit messages short and plain.

## Build and tools

- **Build (Linux):** in `UDT_DLL/premake`: `./premake5 gmake --preset=lin_lin_gmake_gcc`, then `make -C ../.build/lin_lin_gmake_gcc all -j14 config=release_x64`
- **Build (Windows, from Linux):** the same with the preset `lin_win_gmake_mingw`
- **Test:** in `UDT_DLL/.bin/lin_lin_gmake_gcc/x64/release`: `./tests </dev/null`, and `./gui_tests <repo>/demo_files <empty folder>`
- There is no linter or formatter. The scripts for people are listed in `BUILD.md`.

## Must not break

- The results for a demo don't depend on the other demos of the same job or on the thread count (`gui_tests`).
- `Config.xml` can be read by both the C++ and C# versions of the GUI.
- The GUI itself makes no network access.

## Area index

`claude-notes/README.md` lists every file. Read the notes file before changing the area.

| Area | Entry points | Notes |
|---|---|---|
| Where the work stands; decisions; next step | | `01-status.md` |
| How prompts are written and read; the kit this file follows | | `prompt-instructions.md`, `setup-kit.md` |
| Starting a session; the numbered step prompts | | `00-init-prompt.md`, `02-prompt-imgui-gui.md` |
| GUI (C++, Dear ImGui) | `UDT_DLL/src/gui/` | `gui.md` |
| Build, tests, packaging | `UDT_DLL/premake/premake5.lua`, `scripts/` | `build.md` |
| Library: parsing, analysis, threads | `UDT_DLL/src/`, `UDT_DLL/include/uberdemotools.h` | `library.md` |
| Task queue and reports | `taskmanager.md`, `response.md`, `hank.md` | this file, *Team and workflow* |
| Buzzer when all sessions of the project are finished | `tools/claude/session-buzzer.py` | `session-buzzer.md` |
| What has been done, for the user | `changes.md` | this file, *Task queue, response.md and changes.md* |
