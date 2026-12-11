# GUI

## Where it lives

`UDT_DLL/src/gui/`, project `UDT_GUI`. The C# original is `UDT_GUI/src/`.

- `core.hpp` and `config.cpp`, `demos.cpp`, `files.cpp`, `quotes.cpp`, `steam.cpp`, `text.cpp`: everything that needs no window, no Dear
  ImGui. `tests/gui_tests.cpp` covers it.
- `UDT_GUI_CONFIG_LIST` (`core.hpp`): the one list of settings. `ParseConfig` and `FormatConfig` read and write `Config.xml`.
- `demos.cpp`: the only file that calls the library for jobs.
- `app.hpp`, `app.cpp`: `App`, the window's layout, the log, the demo list, and the job thread.
- `tabs.cpp`, `tabs_info.cpp`: the tabs. `dialogs.cpp`: the dialogs and the file browser. `widgets.cpp`: `TableView` and form helpers.
- `platform_glfw.cpp` (Linux), `platform_win32.cpp` (Windows): entry point, window, main loop. `platform_shared.cpp`: font, style, scale,
  when to redraw.
- `imgui/`: Dear ImGui 1.92.9b (f1cc2ae1, MIT), unmodified.

## Invariants

- One job at a time, on `App`'s job thread. The UI is disabled meanwhile, except for the log, its menu and Cancel. A job never touches what
  the UI draws: its results are applied on the main thread when it's done.
- `App::Log*` and `Platform_WakeUp` can be called from any thread.
- Programs are started without a shell (`StartProgram` in `files.cpp`), so file names need no escaping.
- Files read by the GUI have a size limit (`ReadWholeFile`), and the XML and VDF parsers a depth limit. `WriteWholeFile` replaces the file
  only once the new one is complete.
- A `Config.xml` that can't be parsed leaves the defaults alone.
- No network access: "Check for Update" opens the releases page in the web browser.
- On Linux, the GUI uses the `Config.xml` next to it when there is one, else `$XDG_CONFIG_HOME/udt/Config.xml` (`GetConfigFilePath`).

## Checking it

`gui_tests` first. Then the program, on a virtual display so that nothing shows up on the user's desktop:

```bash
Xvfb :77 -screen 0 1280x900x24 &
env -u WAYLAND_DISPLAY -u EGL_PLATFORM DISPLAY=:77 XDG_SESSION_TYPE=x11 XDG_RUNTIME_DIR=<empty folder> HOME=<empty folder> ./UDT_GUI <demos>
```

`xdotool` clicks and types, `import -window root shot.png` takes the screenshot. The Windows program runs the same way with `wine`.

Manual checks: add files and a folder, all Info sub-tabs, a search, a cut by time from a chat message, a chat rule, drag and drop, Exit, and the
settings after a restart.

## Decisions

See *Decisions to review* in `01-status.md`.

## Gotchas

- GLFW 3.4 connects to the desktop's `wayland-0` even without `WAYLAND_DISPLAY`, unless `XDG_SESSION_TYPE` and `XDG_RUNTIME_DIR` are changed.
- The vendored GLFW header is 3.2. Functions from later versions are looked up by hand in `platform_glfw.cpp` and can be missing.
- `platform_glfw.cpp` includes `imgui_impl_glfw.cpp`, which must not be compiled on its own.
