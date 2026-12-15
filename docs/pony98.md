# Pony98, the blank game

The branch `Pony98` is the engine (`main`) and a game that does nothing yet: a camera walking a plain of gentle hills, streamed round it by the engine's world. It is where a new game for the engine starts: the folders are in place, the program opens the card and loops, and every layer has the least it needs. Read this before adding to `src/game/pony98/` or `apps/pony98/`.

## What is there

| File | What it does |
| --- | --- |
| `apps/pony98/main.c` | `PONY98.EXE`: the window, the card (`gfx_startup`), the plain opened and filled, the loop (pump, input, the game's frame, `gfx_frame`), Escape quits |
| `src/game/pony98/play/game.c` | the game proper: `pony_open` (the plain into a `Level`, the camera on it), `pony_fill`, `pony_frame` (the mouse looks, WASD walks, the world loads round the camera, the eye stays `PONY_EYE` over the drawn ground), `pony_close` |
| `src/game/pony98/places/plain.c` | the plain: its height from two waves of the engine's noise (`land_noise`), a palette of four ramps (water, shore, grass, rock), a ground picture for each of the engine's four materials made in code, as a `WorldSource` and a `PicSource` (`docs/world.md`) |
| `src/game/pony98/formats/`, `tables/` | empty, with a README each: what goes there |
| `tests/check_pony98.c` | the game's host test: the palette, the plain opened and filled with no card, a second's walk north with the eye on the ground, the look |

Nothing is read from a file: the game needs no data beside it. `CONTENT_DIR` (`DATA` beside the program) is where its files will go.

## Build and run

- `make pony98-check`: `PONY98.EXE` built for the target and checked (`pe_check`, `tools/check-stack-probes`), and the game's host test run. `make all` runs it and builds `build/pony98.iso`.
- On the target: mount `build/pony98.iso` and run `D:\PONY98.EXE`. The 3dfx driver must be installed; the disc does not carry `glide2x.dll`. Escape quits.

Not yet run on the target: the plain has been built and checked on the host only.

## Where to go from here

The order a game usually grows in, each step a layer of its own (`docs/architecture.md`):

1. **Its land.** Replace `plain_height` with the game's own: a height map in a file of its own (a reader in `formats/`, sampled with `land_bicubic`), noise, or both. Give the tiles pictures from its files through `PicSource.decode` (laid out as `docs/world.md` says) and a marching table for transitions (`land_march`).
2. **Its tables.** The numbers of its rules as record files (`docs/records.md`), merged so a mod can change them.
3. **Its places.** Flats for its towns, a `plant` for its flora, and a `fill` for what stands on a chunk: models, sprites, lamps, doors (`WorldSource`, the slot's arrays and the chunk's heap). A place loaded whole (a dungeon, a house) is a `Level` the game fills itself and hands to `gfx_prepare`.
4. **Its player.** A body of its own (`body.h`) with the camera put on it (`rig.h`) instead of `pony_frame`'s walk over the ground, things to use (`interact.h`), creatures (`entity.h`, `spawn.h`).
5. **Its screens.** Menus, a HUD and text through the engine's pictures (`docs/pictures.md`) and text calls, the console's commands (`docs/console.md`).

Daggerfall, on the branch `dagger`, is the full example of every step: its world, its towns, its dungeons, its player and its screens on this same engine.
