# gfall engine

A 3D engine for Windows 98 on period hardware (a Pentium MMX 233, 64 MB, a Voodoo 1, an AWE64), drawn with Glide 2 and built from Linux. It is written for that machine: gnu90 C with no C runtime, two system DLLs, `glide2x.dll` loaded at runtime, no instruction a Pentium MMX lacks. It has no game of its own: a game is a folder under `src/game/` and a program under `apps/`, on a branch of its own.

| Branch | What it holds |
| --- | --- |
| `main` | the engine, its tests, and `SPINTRI.EXE` (the Glide text demo) |
| `dagger` | Daggerfall, the engine's first game, whole: GFALL, its viewers, its tools and their docs |
| `Pony98` | a blank game to start from: `PONY98.EXE` walks a plain the engine streams (this branch; `docs/pony98.md`) |

What the engine does: the window and the input; files and record files (a game's tables and its mods, merged by id and field); meshes, sprites and their cull; lights, the clock, daylight and weather; bodies that walk and collide; things to use and things that move; entities and spawning; water; a world streamed round the camera, its land, ground and flora (`docs/world.md`); MIDI music and mixed sound; the HUD, text, pictures and a console; and Glide, within a 2 MB texture card.

Where to read: `AGENTS.md` (the rules for anyone changing the code), `docs/architecture.md` (the branches, the layers, where code goes), `docs/world.md` (the streamed world).

## Build

From the repo root:

```
sh tools/check-deps
make
```

| Command | Result |
| --- | --- |
| `make` / `make all` | the layer check, the dependency check, SPINTRI and its disc `build/spintri.iso`, the engine's host tests, and every engine file built for the target and scanned. Run it clean before a commit. |
| `make hostcheck` | the engine's tests on the host: no Windows, no Glide, no game data. |
| `make pony98-check` | `PONY98.EXE` built and checked, and the blank game's host test. |
| `make engine-check` | every engine file built for the 233 and its code scanned (no SSE or P6 instruction, no unprobed large stack frame). |

The tools: `i686-w64-mingw32-gcc` and `i686-w64-mingw32-objdump` (Debian/Ubuntu: `gcc-mingw-w64-i686`, `binutils-mingw-w64-i686`), `xorriso`, `file`, and a native `gcc`.

On the target: mount `build/pony98.iso` and run `D:\PONY98.EXE` (WASD and the mouse walk the plain), or `build/spintri.iso` and `D:\SPINTRI.EXE`. The guest needs the 3dfx Voodoo Graphics driver; do not copy `glide2x.dll` onto a disc. Escape quits.
