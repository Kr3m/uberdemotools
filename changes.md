# uberdemotools — what has been done, by prompt

Up to 2026-12-11. The prompts are in `claude-notes/`. This file is drawn from `claude-notes/01-status.md`
and the commit log; the area notes have the detail. `tools/docs/md2pdf.py changes.md` makes a PDF.

| Prompt | Subject | State |
|---|---|---|
| 00–01 | Init prompt, status | done |
| 02 | The GUI on Linux and Windows with Dear ImGui | built, waiting for your tests |

## 00–01 — Start-up

- `00-init-prompt.md` starts a new chat from nothing. `01-status.md` says where the work stands.
- `CLAUDE.md` holds the rules for every task, and `claude-notes/<area>.md` the detail of each area.

## 02 — The GUI on Linux and Windows

- **New GUI:** `UDT_GUI` is now a C++ program made with Dear ImGui. It does what the C# one does, on both systems, and uses the same `Config.xml`.
  The C# one is still there.
- **Windows builds from Linux:** `UDT_DLL/premake/lin_win_gmake_mingw.sh` makes all the Windows programs on your Linux computer.
- **Tests:** `gui_tests` checks the GUI's analysis, searches, cuts and conversions with your demo files.
- **Fixed on the way:** the test suite crashed on Linux. Damage and weapon stats could go to the wrong player when several demos were analyzed
  together. On Linux, worker threads were joined twice, and searching or cutting
  many demos crashed.
- What to review is in `claude-notes/01-status.md`, under *Decisions to review* and *Not checked*.

## Outside the numbered steps

- **Team:** Claude does the work; Hank coordinates through `taskmanager.md` and `response.md`.
