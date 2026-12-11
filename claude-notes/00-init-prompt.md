# uberdemotools initialization prompt

Paste everything below the line into a fresh session started in `/home/kevin/GitHub/uberdemotools`. The session needs no
memory of earlier chats: `CLAUDE.md`, `claude-notes/01-status.md` and the notes hold everything.

---

Mode: read-only
Plan: first
Commit: no

## What this is

uberdemotools (UDT) is a set of tools for analyzing, cutting, converting, modifying and viewing Quake 3, Quake Live and Return to Castle Wolfenstein demo files.

## Do this now

1. Read `CLAUDE.md` (the rules), then `claude-notes/01-status.md` (what is done, decided and open, and
   which step is next), then `claude-notes/README.md`.
2. Check the state matches the status file: `git status -sb`, `git log --oneline | head`, `ls`, and that
   the symlinks under `tmp/` resolve. Do not change anything.
3. Report in a few lines: where the project stands, the next step, the open decisions with the
   recommendations, and anything in the status file that no longer matches what you see.
4. Wait. When the user says go, open the next step's prompt and follow it. Each step's prompt ends by
   updating `01-status.md` and `changes.md`.

## The steps

| Step | Prompt | Closes when |
|---|---|---|
| 2 | `02-prompt-imgui-gui.md` | `UDT_GUI` builds for Linux and Windows, `gui_tests` passes, and Kr3m has tested and merged it |
