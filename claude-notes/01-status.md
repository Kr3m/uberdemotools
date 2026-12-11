# Status

Updated 2026-12-11 (step 02 built). **Update this file in the last commit of every step.** It is the
hand-over between sessions: a new session reads `CLAUDE.md`, then this.

## Where things stand

- **Done:** the project workflow, and the GUI's port to Dear ImGui for Linux and Windows, on branch `linux`.
- **Next:** Kr3m tests it and merges `linux` into `dev`. Then the open decisions below.
- Nothing has been pushed.

## Steps

| Step | Prompt | State |
|---|---|---|
| 02 | `02-prompt-imgui-gui.md` | built, waiting for Kr3m's tests and merge |

## Open decisions (for the user)

| # | Question | Recommendation |
|---|---|---|
| 1 | Remove the C# GUI and libcurl? | Yes, once the new GUI has been used for a while |
| 2 | Compare the Windows program with the official release using REA? It has to be downloaded first | Only if something seems to behave differently |
| 3 | Cut matches whose start is missing from the demo from the beginning of the demo? No demo is written for them now | Yes |
| 4 | Bring the automatic updater back? | No: it would replace this GUI with the official C# one |

## Decisions to review

| Step | Decision | Instead of | Revert |
|---|---|---|---|
| 02 | `dev` and `linux` start from `viewer-map-image-gen`, the branch that was checked out | `develop` | rebase |
| 02 | The C# GUI stays in `UDT_GUI/` | removing it | |
| 02 | No automatic updater: the menu opens the releases page | porting it with libcurl | `App::DrawMenuBar` |
| 02 | Conversion to dm_91 | to dm_90, which the library can't write | `tabs.cpp` |
| 02 | The GUI has its own file browser | the system's dialogs, which need GTK or a portal on Linux | `dialogs.cpp` |
| 02 | Best stats are in color | in bold, which needs a second font | `tabs_info.cpp` |
| 02 | The version is 0.8.0 | 0.7.3 | `UDT_GUI_VERSION` |
| 02 | Files dropped during a job are refused with a warning; shortcuts (.lnk) aren't followed | queuing them; resolving them | `App::OnPathsDropped` |
| 02 | Cutting several selected rows uses those of the first one's gamestate | one cut per gamestate | `App` |
| 02 | Stats that come before the first scoreboard are dropped | giving them to the player with client number 0 | `plug_in_stats.cpp`, `StartDemoAnalysis` |

## Not checked

- The Windows program on a real Windows: it ran under wine only.
- The builds with Visual C++, Zig, and MinGW on Windows.
- High-DPI displays.
- Steam's folders with a real Steam installation. `gui_tests` uses made-up ones.

## Verification log

- 2026-12-11: project created from the AIProjectManager template.
- 2026-12-11, Linux (GCC 15) and Windows (MinGW 13, built on Linux), release and debug: everything builds. `tests` passes on Linux.
  `gui_tests` passes on Linux and, with wine, on Windows, with the 156 demos of `demo_files`.
- 2026-12-11: both programs were used by hand on a virtual display. On Linux: all tabs, folder scan, file browser, search, chat rule, cut by
  time, JSON export, drag and drop, Exit. With wine: folder scan, stats, settings, file browser.
- 2026-12-11: Kr3m's first run crashed in a search (file descriptor leak, fixed). Checked again with copies of 70 of their Quake Live demos and a
  limit of 1024 open files: analysis, search and cut work.
- 2026-12-11, REA: `UDT_GUI.exe` only needs DLLs that come with Windows, has its icon, ASLR and DEP, and imports no networking library. The Linux
  program has PIE, full RELRO, a stack protector and no run path.
