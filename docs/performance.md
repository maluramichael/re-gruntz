# Frame time at 3840x2160

Measured on 2026-12-29 on a Mac with an Apple M5 Max (18 cores, 128 GB), macOS 26.6, `master` at c274722, release build.

**Limit:** 10 ms for drawing the level and showing it, the step of the game rules. The default settings stay below it, so nothing was changed and there is no second render backend.

## Results

Every level (1 to 32), 40 frames each, three runs, load average 16 to 22. Times are medians in milliseconds, given as the range of the three runs.

| Picture drawn, shown in a 3840x2160 window | Draw | Show | Both | Both, 95th percentile |
|---|---|---|---|---|
| 960x540 (default: whole factor 4) | 0.38 to 0.40 | 6.1 to 6.2 | 6.5 to 6.7 | 7.4 to 8.0 |
| 3840x2160 (typed picture size, `-res 3840x2160`) | 2.2 to 2.3 | 4.3 to 4.5 | 6.6 to 7.0 | 10.7 to 11.2 |

- In the default case, about 1.8 ms of "show" is the game stretching the picture to window size on the CPU (`Window::present` in `engine/platform/game_window.cpp`, since GRU-6595 only with a free factor). The rest is the upload to the graphics card.
- With a typed picture size of 3840x2160 the heaviest levels take 6.3 to 6.7 ms to draw, so they end up slightly above 10 ms. The launcher offers nothing larger than 1280x960.
- With the machine busy (load average 27 to 38) the default case was 0.7 ms to draw and 8 to 10 ms to show.

## How it was measured

A throwaway program linked against the engine started each level, advanced it 20 steps and then timed `Session::draw` and `Window::present` once per step, sound off and nothing visible. A hidden window of anvil does not upload anything, so the upload was timed separately on a hidden SDL window with the Metal renderer: update a 3840x2160 streaming texture, copy it to a target of the same size and read one pixel back, which waits for the graphics card.

Not included: compositor and vsync of a visible window, Windows (GDI) and Linux.

## If it becomes too slow

Since GRU-6595 the picture goes out in its own size when the factor is whole, and `re::sdl::Window::present` scales it: no stretch on the CPU and a smaller upload (not measured again). If drawing is the slow part, draw on more threads.
