# Build, tests, packaging

## Where it lives

- `UDT_DLL/premake/premake5.lua`: every project and preset. `BUILD.md`: the scripts for people.
- Output: `UDT_DLL/.bin/<preset>/x64/<release|debug>/`. Temporary files: `UDT_DLL/.build/<preset>/`. Both are ignored by git.
- `scripts/`: packaging.

## Invariants

- Windows headers and libraries are written in lower case, which MinGW on Linux needs and Windows doesn't mind.
- Files are CRLF in the working copy, except for the scripts and the workflow's files (`.gitattributes`). `premake5.lua` is LF or CRLF: keep
  what the file has.

## Checks

- `tests` waits for a key at the end: run it with `</dev/null`.
- `gui_tests <demo_files> <empty folder>` takes 30 seconds. Under wine: `xvfb-run -a wine gui_tests.exe …`.
- Address and undefined behavior sanitizers: compile `src/*.cpp`, `src/linux/*.cpp`, the GUI's window-less files and `gui_tests.cpp` with
  `-fsanitize=address,undefined`. Expected: `memcpy` with a null pointer and no bytes (twice), and 16 bytes leaked per worker thread.

## Gotchas

- The shell of an automated session can allow far more open files (524288) than a normal terminal (1024). Test with `ulimit -Sn 1024`.
- MinGW: the flavor of the compiler is `-posix`, for `std::thread`. `--exclude-libs,ALL` keeps `UDT.dll` from exporting libgcc's functions,
  which breaks the programs that link with it.
- premake's makefiles don't make resource files wait for the output folder. The override of `pchRules` fixes that.
- Not tried since the GUI was added: Visual C++, Zig and MinGW on Windows.
