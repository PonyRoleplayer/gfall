# Frame profile

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

Where a frame's time goes, measured on the machine it runs on. Read this before editing `src/engine/core/prof.c` or the stage marks in `draw.c`, or before setting a budget anywhere (`docs/streaming.md` sets its own from these numbers).

## How it is measured

The Pentium's time-stamp counter (`rdtsc`, Pentium and later, about 11 cycles a read) counts the CPU's cycles. `prof_begin` and `prof_end` read it round each stage of `draw_frame`; a stage marked twice in a frame adds up. Always on: about 30 reads a frame, a few hundred cycles.

The cycles become milliseconds by calibration, not by an assumed clock: each frame `draw_frame` hands `prof_frame` a performance-counter reading, and over the first quarter second of frames the two are compared (gaps longer than a second, a load or the console, are left out). A 233 shows 233 MHz.

Each stage is summed over a window of about half a second of frames; at its end the mean and the worst single frame are kept. The panel and the console show the last full window.

## The stages

| Stage | What is in it |
|---|---|
| `frame` | The whole of `draw_frame`, the stages below inside it |
| `sim` | The clock and the weather, the walker, the use key and the movers |
| `sound` | `ambience_frame`: the soundscape, the voices' gains, mixing and the card's refill |
| `sky` | The sky pass |
| `cull` | `scene_visible_models`: the frustum and the occlusion cells |
| `models` | Drawing the visible models |
| `decals` | The light decals |
| `windows` | The lit windows' night pass |
| `sprites` | `scene_visible_sprites` and drawing them |
| `precip` | Rain and snow |
| `overlay` | The debug views, the use line, the HUD, a viewer's panels, notes, the build stamp |
| `swap` | `grBufferSwap` |
| `stream` | The world stream's loading and uploads (`docs/streaming.md`), when there is one |
| `play` | The game's own frame, outside `draw_frame`: its rules, bodies and motors, its HUD's sums. The game brackets it with `prof_begin(PROF_PLAY)` and `prof_end`; 0 in the viewers. The game aims at 2 ms or less on the 233 (`docs/game.md`) |

**The card works alongside.** The Voodoo draws from a command FIFO while the CPU goes on. A stage's time is the CPU's own work (transform, clip, project, set up), plus any time it waited because the FIFO was full. The card's fill shows mostly in `swap`, where the CPU waits for the frame to finish before the buffers turn, and with `vsync` on, for the screen's refresh too. So: a big `models` is CPU-bound geometry; a big `swap` with `vsync off` is fill (too many pixels, too many blended passes).

The time outside `frame` (the viewer's own loop, Windows' messages) is the difference between `frame` and the frame time in the fps corner.

## Where to read it

- `prof` in the console: each stage's mean and worst, in ms, with the calibrated clock.
- `prof log [label]`: the same, and written to a file of its own beside the program, `prof_YYYY-MM-DDTHHMMSS[_label].log` (the label's words joined by underscores; take as many as you like and hand them over together), as a block: the label and the build, the mode, vsync, the frames a second, the limit, the texture details, the clock and the frames counted, where the camera stands, and the table. For a machine with no network: stand where it is slow, open the console, `prof log hold corridor`, and carry the one file back. The numbers are the last half second before the console opened.
- LEVELFALL: P shows the profile panel, top centre (`profpanel=1` in `levelfall.cfg` opens it at start), and each F12 bookmark logs a `# prof` line with the means.

## The time spare before the retrace

`prof_spare_ms(vsync, fallback_ms)` is the one budget worked out here, the time a stream may load in, because it reads the last frame's stages. `gfx_stream_budget(fallback_ms)` is the same with the card's vsync setting, and it is what a program calls. The last frame's work is `frame` less `swap`. The sum finds the first 60 Hz retrace that work can make with 2.5 ms over (the 1 ms floor and the 1.5 ms margin), and gives what is left before it less the margin, held to 1..8 ms. A frame that would miss its retrace counts to the next one, since it shows there anyway. With vsync off, before calibration, or with no frame timed, the answer is the caller's `fallback_ms`, as each program chooses its own. `tests/check_engine.c` holds the sums (`check_prof_spare`).

## Before the 233: the target's own code under wine

`tools/drawbench` runs the engine's frame as the 233 would compile it (i686, `-march=pentium-mmx -mfpmath=387`, the same sources as LEVELFALL) under wine, with a `glide2x.dll` of its own that answers as a Voodoo 1 (4 MB, a 2 MB TMU), counts what it is sent and draws nothing. No window opens. `sh tools/drawbench/build` writes `build/drawbench/`; `sh tools/drawbench/build run` prints each stage's mean and worst over each pass and what the card was sent a frame, and `prof` samples the main thread by function (`names.py`). The passes: Privateer's Hold and Daggerfall's castle, turned round at their start and at 48 of their flats; Daggerfall loaded whole and the stream at Daggerfall, turned round at their start and at a grid of standpoints; the stream walked east 22 chunks with each frame's `wild_update` and the stream's longest step by its name; a check of `df_ifloord` on the x87 at both precisions; the land's sampler alone; and, with `BENCH_MESHES=1`, every ARCH3D model parsed (`BENCH_MESH_RECORD=r` one, many times). `BENCH_OCC`, `BENCH_REST`, `BENCH_FAR`, `BENCH_REPEAT` and `BENCH_SAMPLE_US` are in the file's header.

What its first runs found and changed (2026-12-04): the occlusion cells cost a third to half of an outdoor frame and hid nothing, and rest now (`docs/culling.md`, When occlusion does not pay); the game's views write 64 faces into them, not 128; the land's sampler and the ARCH3D parser cut floats without the x87's mode switch (`df_ifloord`, `docs/streaming.md`, What the land costs; `docs/culling.md`, T-junctions), and the weld scans a face's shortest axis; a full card's eviction walks its pictures once a batch; and a dungeon's stream walked its whole light, mover and water arrays every frame, 15,488, 30,976 and 7,744 records, where it walks its done slots now (`docs/streaming.md`, The slots): Privateer's Hold by block 118 us a frame to 89. What is left is in `docs/gaps-to-fix.md`, section 2. Loads, by the world's own stages (`world_load_times`), on the host: Daggerfall's castle 26 ms (blocks, most of it the ARCH3D parse, 12; pictures 10.6; doors 1), Daggerfall loaded whole 43 ms (blocks 26, pictures 11.5, the rest 3.5); a stream's first view primed (`gfx_prime`) 2 to 2.7 ms. A second or two on the 233, behind the loading screen.

What it measures is the x87 code's cost relative to itself: a 32-bit x87 build on a modern core is about three times slower against its own SSE build, so the shares here are nearer the Pentium's than a host build's. It cannot see Glide's own triangle setup on the Pentium (the stub returns at once), the Voodoo's fill, Win98's heap (wine's `HeapCreate` and `HeapDestroy` cost differently) or the sound card. Take the host microseconds as 50 or more times on the 233. While the sampler runs, its suspensions inflate times: read times from `run`, shares from `prof`.

## Baseline

To be measured on the 233 with the Voodoo 1 (LEVELFALL, 640 × 480, `vsync off`): Privateer's Hold at the start marker, Daggerfall's square at noon and at night, a Daggerfall street at far 1400 and at 8192.
