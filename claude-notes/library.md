# Library

## Where it lives

`UDT_DLL/src/*.cpp`, API in `UDT_DLL/include/uberdemotools.h`.

- `multi_threaded_processing.cpp`, `threads.cpp`: the worker threads of a job.
- `plug_in_*.cpp`: the analyzers. One object per thread handles all of that thread's demos.

## Invariants

- An analyzer's `StartDemoAnalysis` resets everything that depends on the demo. `gui_tests` compares the stats of a job with 1 and 4 threads.
- On Linux, a thread is joined once: `udtThread::Join` and `TimedJoin` release the handle when they succeed.
- `udtInitLibrary` comes first, `udtShutDownLibrary` last.

## Gotchas

- Quake Live can send stats before the first scoreboard. They are keyed by scoreboard position, so the players aren't known yet and the stats are
  dropped.
- Two conversions of the same demo can differ by the unused byte at the end of a message.
