# Step 02: Port the GUI to Dear ImGui

Mode: full
Plan: go
Commit: yes

## Goal

Kr3m, 2026-12-11: "I'd like you to port this project to a Linux compatible app using imgui for both that and the
Windows version. We'll create a new branch called dev and linux. make changes in linux, and i'll merge them to dev
for resting when I wake up." REA and the existing source code are to be used.

The library, command-line tools and viewer already ran on Linux, so the work is the GUI.

## Read first

`CLAUDE.md`, `claude-notes/01-status.md`, `claude-notes/gui.md`, `claude-notes/build.md`.

## Do

1. Write the C++ GUI in `UDT_DLL/src/gui`, with the features and the `Config.xml` of the C# one.
2. Build it for Linux and Windows with the existing build script.
3. Test the parts that don't need a window (`gui_tests`), then both programs by hand.

## Done when

- `UDT_GUI` builds for both systems, and `tests` and `gui_tests` pass.
- Kr3m has tested it on Linux and on a real Windows, and merged `linux` into `dev`.
- Notes, `01-status.md` and `changes.md` updated in the closing commit.

## Not in this step

- Removing the C# GUI.
- The automatic updater.
