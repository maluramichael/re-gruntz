Item-specific pressure plates now show which tool or toy they ask for, and re-gruntz builds natively on macOS.

**Closer to the original**
- Pressure plates that need a certain tool or toy carry its icon again. Before, they looked like blank plates.
- Computer Gruntz with hit-and-run behaviour no longer leave a tile blocked.

**macOS (Apple Silicon)**
- Native build with clang and SDL2, no Wine. There is no download yet: build it with `sh tools/build-mac.sh`.
- Level music plays through the system synthesizer.

**New and improved**
- The in-game menu can be used with the mouse and has a Graphics tab (display mode, scaling, borders).
- Starting `gruntz.exe` without arguments finds your game folder.
- Videos recorded with `-showcase-record` include the level music.
- The autopilot can play just a stretch of the campaign (`-autopilot-from`, `-autopilot-to`, also in the launcher).

You need your own copy of Gruntz. No game data is included. The setup is not signed, so Windows SmartScreen warns on the first start.
