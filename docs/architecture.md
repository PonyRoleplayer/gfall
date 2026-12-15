# Architecture

How the tree is laid out, the one rule between its parts, and where new code goes. Read this before adding a file or a folder.

## The branches

`main` is the engine alone (this branch is `Pony98`: the engine and the blank game, `docs/pony98.md`): a 3D engine for Windows 98 on period hardware (a Pentium MMX 233, a Voodoo 1 over Glide 2, an AWE64), with no game. Its games live on branches of their own, each the engine plus a game folder and its programs:

| Branch | What it holds |
| --- | --- |
| `main` | the engine, its tests, SPINTRI (the Glide text demo) |
| `dagger` | Daggerfall, the engine's first game, whole: `src/game/dagger/`, GFALL, LEVELFALL, RENDERFALL, DATFALL, dfrec, FALLKIT, their tests and their docs, as `main` was on 2026-12-15 |
| `Pony98` | a blank game to start from: `src/game/pony98/` and its program, the engine's world open on a plain |

An engine change is made here and brought into a game's branch by merging `main` into it. A game's change stays on its branch.

## The layers

```
apps/                     the programs: a window, a loop, the keys
  spintri/                  the Glide text demo (links nothing else)
src/game/<name>/          a game, all of it (none on main):
  play/                     its rules and state, its player, screens, saves
  places/                   a place of its built into the engine's Level
  tables/                   its rules for dressing a place
  formats/                  its files, read
src/engine/               the engine: knows Glide, Win98 and the 233, no game
tests/                    hostcheck: the engine's tests, run natively
tools/                    scripts: check-deps, check-layers, check-stack-probes
```

**A game is a folder under `src/game/`** with the four folders above, using the engine and never another game. The engine has no player: it gives a camera, a body that walks (`walker`, `body`), things to use (`interact`), things that move (`entity`), a streamed world (`world`). A game makes its own player out of them, with its own sheet, rules and screens.

**The rule:** a file includes its own layer and the ones below it, never one above. The order runs engine, formats, tables, places, play, apps. A game never includes another game. `tests/` may include anything. `make` runs `tools/check-layers` before anything builds, and it fails on an upward include or a cross-game include.

The rule keeps each layer testable without the ones above it and replaceable without the ones below. The engine draws any game. The formats read files for any program, a viewer as well as the game. Places do not know there is a player with a sword.

The engine never calls up into the game by name. When it needs the game, the game installs a hook: `interact_set_handler`, `gfx_set_extra`, `gfx_set_under`, the loader registry (`loader_register`), a streamed world's `WorldSource` (`docs/world.md`).

## What each part does

`src/engine/` has eight folders. AGENTS.md describes each file.

| Folder | What it is |
| --- | --- |
| `core` | types, the x87's maths and rounding, the heap, the log, the frame profile, the view's size |
| `platform` | the Win32 entry and window, the input, files beside the program and under its root, WINMM |
| `assets` | the virtual file system, the loader registry, the engine's formats (mesh, texture, palette, level), record files (`docs/records.md`) |
| `scene` | placed meshes and sprites and their cull, lights, the clock and the daylight, the weather, collision and bodies, the stream of chunks, interaction and the keep, the automap, entities and spawning, water, a generic inventory and character |
| `world` | a streamed world: the land, its pictures, the session over the stream (`docs/world.md`) |
| `gfx` | Glide: the card's state, textures and their residency, the draw, the sky, the camera and its rig, the frame's pace |
| `sound` | MIDI music, the mixer, voices, the card's stream, the ambience |
| `ui` | the HUD, text, the console and its commands, pictures on the screen, screenshots, the build stamp |

The engine's five largest files were split on 2026-11-29: moves with no change of behaviour, what a family's parts share in a header of its own (`*_internal.h`, which nothing outside the family includes), a static two parts share made extern under the family's prefix. What runs per face or per corner stayed in one file with its callers, so it keeps its inlining; where another part needs such a function, it calls a wrapper (`dr_emit_poly`).

| File | Was | Now |
|---|---|---|
| `gfx/draw.c` | 128 KB | `draw.c` (the frame), `drawmodel.c` (faces and models), `drawuse.c`, `drawsky.c`, `drawflat.c`, `drawdiag.c`, `drawlight.c`; `draw_internal.h` (`docs/glide.md`, Draw's files) |
| `scene/scene.c` | 83 KB | `scene.c` (instances, meshes, rays), `sceneface.c`, `scenecull.c`, `sceneocc.c`, `sceneseam.c`; `scene_internal.h` (`docs/culling.md`, The scene's files) |
| `scene/light.c` | 66 KB | `light.c`, `lightcut.c`, `lightstream.c`, `lightpic.c`; `light_internal.h` (`docs/lighting.md`, The light's files) |
| `gfx/glide.c` | 65 KB | `glide.c` (the card's state), `glideopen.c`, `glidedraw.c`, `glidetex.c`; `glide_internal.h` (`docs/glide.md`, Glide's files) |
| `ui/console.c` | 50 KB | `console.c` (the panel), `concmds.c` (the table, the engine's commands), `conworld.c`; `console_internal.h` (`docs/console.md`) |

**The engine takes values, a game supplies them.** The engine owns how things work: how weather rolls and blends, how fog draws, how a body walks, how a world streams. Its numbers are defaults, so it runs with no data, and it takes a game's numbers through setters, each with a getter for its default (`weather_set_look` and `weather_look`), or through a source the game fills (`WorldSource`, `PicSource`). An engine table a game may want to change gets a setter and a getter. A table only the game uses stays in the game.

## Where new code goes

1. Is it about Glide, the window, the card, sound output, or something any game would need? Put it in **engine**.
2. Does it read a game's file? Put it in that game's **formats**. From here down, each folder is a game's own, under `src/game/<name>/`.
3. Is it a game's rule that picks what a place contains or looks like (a table, odds, a swap)? Put it in **tables**.
4. Does it turn files and tables into a Level, or fill a streamed world's chunks (`WorldSource`)? Put it in **places**.
5. Is it about the player, the rules of play, a screen, a save? Put it in **play**. The engine never gets a player; it gets the generic part the player needs (a key, a hook, a body's rule).
6. Is it a key, a panel, or a diagnostic for one program? Put it in that program's **apps** folder.

When a lower layer needs something from a higher one, the lower layer gains a hook, and the higher one installs it.

## Conventions

- **A header defines an interface.** A module may span several C files. Keep local helpers and state private. Document format quirks and dependencies at the interface that uses them.
- **Names** are snake_case, prefixed by the module: `world_open`, `land_chunk`, `picpool_slot`. Types are `CamelCase`.
- **Lifetimes.** Something that lives for the process is `x_startup` / `x_shutdown` with `mem_keep`. A place's data lives in that place's heap (`docs/memory.md`). Per-frame work is `x_step` or `x_frame`, takes `dt` in seconds, and skips itself while `gfx_paused()`.
- **No Win32 below `apps/` and `src/engine/platform`**, except where the engine guards it with `DF_HOST`. `src/game/` is plain C, so hostcheck builds it.
- **Docs.** Behavior a later edit must keep goes in `docs/` before the commit (AGENTS.md, "Document the change"). The engine's docs were written while Daggerfall was its game: they name its files and its docs as examples, which are on the branch `dagger`.

## Tests

`make hostcheck` builds the plain-C engine (`ENGINE_HOST_SRC`) with `tests/` and runs it on the host: `check_engine.c` (record files, transforms, the camera, culling, mips, loaders, the VFS, the console, the clock, the weather, sound, using things, entities, the keep, the stream, spawning, the pace and profile sums, the inventory and the character), `check_openworld.c` (the streamed world over a made-up game), and the input harness (`check_input.c`, the real `input.c` against a small Win32 stand-in). The host has no card: `tests/host_card.c` stands in for texcache's uploads, the sky's bodies and the text.

`make engine-check` builds every engine file (`ENGINE_SRC`) for the target, a file at a time, and scans the code: no instruction a P55C lacks, no unprobed large stack frame.

## Windows 98 stack growth

A program on the engine has no C runtime to pre-touch its stack, and Windows 98 commits its stack 4 KB at a time behind a guard page. A function whose frame is larger than a page, entered with a plain `sub esp`, skips the guard page, and its next push lands on an uncommitted page: the program faults. (Daggerfall's GFALL did, on 2026-11-07: a 15 KB strip inlined into the function that presents the screen.) Host tests cannot see it.

So a program and the engine are built with `-mstack-arg-probe`, overriding the common `-mno-stack-arg-probe`: libgcc's statically linked `___chkstk_ms` touches each page before a large frame takes it. It adds no DLL import and no CRT start. `tools/check-stack-probes` reads an `objdump -d` listing and fails on any immediate `sub esp` of a page or more; `make engine-check` runs it over the engine, and a game's check runs it over its program.

## What each program links

| Program | Links |
| --- | --- |
| hostcheck | the plain-C engine and `tests/` |
| SPINTRI | its own `main.c` alone |
| PONY98 | the engine (`ENGINE_SRC`), `src/game/pony98/` and its own `main.c` (`docs/pony98.md`) |
| a game's program | the engine (`ENGINE_SRC`) and its game's folder |

Every executable passes the same PE check (`pe_check` in the Makefile): PE32, 80386, GUI, Windows 4.0, KERNEL32 and USER32 only, glide2x.dll bound at runtime, no P6 or SSE instruction.
