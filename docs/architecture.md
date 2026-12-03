# Architecture

How the tree is laid out, the one rule between its parts, and where new code goes. Read this before adding a file or a folder.

## The layers

```
apps/                     the programs: a window, a loop, the keys
  gfall/  levelfall/  renderfall/  spintri/
src/game/dagger/          Daggerfall, the one game, all of it:
  play/                     its rules and state, its player, screens, saves
  places/                   a Daggerfall place built into the engine's Level
  tables/                   Daggerfall's rules for dressing a place
  formats/                  Daggerfall's files, read
src/engine/               the engine: knows Glide, Win98 and the 233, no game
tests/                    hostcheck: the engine's and the game's tests, run natively
tools/                    scripts: check-deps, check-layers
```

**A game is a folder under `src/game/`.** Everything that is Daggerfall's is in `src/game/dagger/`: its files, its tables, its places, and its game proper, the player included. The engine has no player: it gives a camera, a body that walks (`walker`), things to use (`interact`) and things that move (`entity`). A game makes its own player out of them, with its own sheet, rules and screens. A second game would be `src/game/<name>/` with the same four folders, using the engine and never another game.

**The rule:** a file includes its own layer and the ones below it, never one above. The order runs engine, formats, tables, places, play, apps. A game never includes another game. `tests/` may include anything. `make` runs `tools/check-layers` before anything builds, and it fails on an upward include or a cross-game include.

The rule keeps each layer testable without the ones above it and replaceable without the ones below. The engine draws any game. The formats read files for any program, a viewer as well as the game. Places do not know there is a player with a sword. The game does not know how a BSA is laid out.

The engine never calls up into the game by name. When it needs the game, the game installs a hook: `interact_set_handler`, `gfx_set_extra`, `gfx_set_under`, the loader registry (`dagger_bind_loaders`).

## What each part does

### `src/engine/`
Generic. Seven folders: `core`, `platform`, `assets`, `scene`, `gfx`, `sound` and `ui`. AGENTS.md describes each one. A new engine feature gets a doc in `docs/` and, when it can be switched, a console variable (`docs/console.md`).

The engine's five largest files were split on 2026-11-29, as the game's were (`docs/game-performance-audit.md`, Sizes): moves with no change of behaviour, what a family's parts share in a header of its own (`*_internal.h`, which nothing outside the family includes), a static two parts share made extern under the family's prefix. What runs per face or per corner stayed in one file with its callers, so it keeps its inlining; where another part needs such a function, it calls a wrapper (`dr_emit_poly`).

| File | Was | Now |
|---|---|---|
| `gfx/draw.c` | 128 KB | `draw.c` 32 (the frame), `drawmodel.c` 32 (faces and models), `drawuse.c` 17, `drawsky.c` 14, `drawflat.c` 12, `drawdiag.c` 11, `drawlight.c` 10; `draw_internal.h` (`docs/glide.md`, Draw's files) |
| `scene/scene.c` | 83 KB | `scene.c` 17 (instances, meshes, rays), `sceneface.c` 20, `scenecull.c` 16, `sceneocc.c` 14, `sceneseam.c` 11; `scene_internal.h` (`docs/culling.md`, The scene's files) |
| `scene/light.c` | 66 KB | `light.c` 16, `lightcut.c` 23, `lightstream.c` 20, `lightpic.c` 6; `light_internal.h` (`docs/lighting.md`, The light's files) |
| `gfx/glide.c` | 65 KB | `glide.c` 9 (the card's state), `glideopen.c` 19, `glidedraw.c` 17, `glidetex.c` 16; `glide_internal.h` (`docs/glide.md`, Glide's files) |
| `ui/console.c` | 50 KB | `console.c` 13 (the panel), `concmds.c` 26 (the table, the engine's commands), `conworld.c` 12; `console_internal.h` (`docs/console.md`) |

The viewers' own `apps/levelfall/main.c` (134 KB) and `apps/datfall/main.c` (131 KB) are theirs to split.

### `src/game/dagger/formats/`
One module per Daggerfall file or family of files. Each turns the bytes into engine types (`Mesh`, `Image`, a `Scene` block, a clip, a song) or a small table of its own.

| Module | Reads |
| --- | --- |
| `bsa` | the BSA archive directory, named and numbered |
| `arch3d` | ARCH3D.BSA models into engine meshes |
| `texture` | TEXTURE.### pictures and their frames |
| `palette` | a .COL palette |
| `fnt` | FONT0000.FNT into the engine's glyph sheet |
| `img` | IMG pictures, the HUD's and the screens' (uncompressed for now); RAW pictures; uncompressed BSS animations, including the classic HUD compass |
| `cif` | CIF pictures: a face's frames, a weapon's armed picture and its swings |
| `classcfg` | CLASS*.CFG, the classes |
| `rdb` | an RDB block (a dungeon's): models, flats, lights, actions, markers |
| `rmb` | an RMB block (a town's or a house's inside) |
| `dungeon` | the location index (MAPS.BSA): places, their blocks and climates |
| `worldmap` | WOODS.WLD's heights, CLIMATE.PAK, every location's map pixel |
| `skyfile` | SKY##.DAT and the night skies |
| `sndfile` | DAGGER.SND's clips |
| `hmi` | MIDI.BSA's HMI songs |
| `climate.h` | the climate ids and texture families the files use |
| `bind` | registers the readers with the engine's loader registry |

### `src/game/dagger/tables/`
Daggerfall's rules for what a place has, as Daggerfall Unity carries them, read for what they do.

| Module | Decides |
| --- | --- |
| `maindat` | MAIN.DAT: cooking it, whether it is stale, the load order, merging each `.DAT` into the tables (`docs/data.md`) |
| `classic` | classic's tables inside FALL.EXE, for cooking MAIN.DAT only |
| `forecast` | the weather's odds by climate and season, and each kind's look (records) |
| `swaps` | a face's picture by climate and season, and which ones are windows |
| `sounds` | a place's songs, ambience and sounding flats |
| `enemies` | the creature kinds and the encounter tables (records), and the rules that place them |
| `calendar` | Tamriel's calendar (records), installed in the clock |
| `careers` | the classes, races and skills (records) a character is built from |

### `src/game/dagger/places/`
A place, built: what the engine draws, hears, walks on and uses.

| Module | Builds |
| --- | --- |
| `world` | one place loaded whole: a dungeon, a town, a house's inside. Five files since 2026-11-29: `world.c` assembles the place, keeps it and answers for it; `worldblocks.c` its blocks, markers and doors; `worldpics.c` its pictures; `worldfoes.c` its creatures and people; `worldlights.c` its water, lights, lamps and emitters. `world_internal.h` is what they share (the `World`, its limits, calls named `wld_`) |
| `wild` | the world streamed round the camera, chunk by chunk. Four files since 2026-11-29: `wild.c` the session and a chunk's steps; `wildland.c` the land and the far ground; `wildtown.c` a town's block; `wildflora.c` the flora. `wild_internal.h` is what they share (the `Chunk`, its limits, calls named `wl_`) |
| `terrain` | the land's heights, tiles and meshes |
| `wres` | the streamed world's pictures and meshes, by session |
| `people` | townspeople walking a streamed town |
| `doors` | the doors, levers, passages and people a block names, as usables and movers |

### `src/game/dagger/play/`
The root coordinates the frame (`play.c`), shared session state (`state.c`),
global configuration and console cheats. Each folder owns a gameplay responsibility.

- `character/` owns creation, careers in play, progression, vitals, survival, rest and ailments.
- `combat/` owns melee and weapons, creature AI, dungeon actors and encounters. The dungeon actors are three files: `dungeon.c` is the table of creatures (what each is, its keep row, the calls the rest of the game asks them through), `blows.c` what hits a creature and the player's blows and arrows, `motor.c` the creatures' own step; `dungeon_internal.h` is what they share (names beginning `dg_`), and nothing else includes it.
- `input/` owns controls, activation, steering, movement (wading in the land's water among it) and the player's footsteps (`steps.c`).
- `items/` owns inventory, descriptions, ground containers and the possessions controller.
- `magic/` owns effects, casting, equipment enchantments, potions and spell services.
- `people/` owns dialogue, standing, entry rules, law, guilds, commerce, the politics, the region events (`events.c` the clock, `eventstown.c` what the towns show; docs/game-events.md) and the street's talk (`chatter.c`, and `talkevents.c` during events; docs/game-street-talk.md).
- `quests/` owns quest selection, binding, interpretation, events, text and persistence. [Quest machine layout](game-quests.md#implementation-layout) lists each module.
- `save/` owns the save codec (streamed through a 64 KiB window, no row limits: `docs/game.md`, Saves, streamed) and slot selection.
- `objects.c` allocates stable pages for the live object store and save staging, and keeps the store's id index (a row by its id without a walk). `state.c` owns live record identity and ownership, and `object_serial`, which tells a caller the rows may have changed.
- `state.c` (the play root) also owns the place state: the world seed, the seeds a place's piles, creatures and shops derive from, the place rows of dungeons and the one sweep every three days (`docs/game.md`, Place state).
- `moonsky.c` and `outdoors.c` (the play root) own the outdoors beyond the hour: the moons on the sky and the light they give, and the one tint the outdoors take, composed from a town's events, the haunted nights, the desert's sand, an eclipse and the moonlight, with the morning mist's rule (`docs/game-additions.md`, `docs/daylight.md`). `noises.c` (the root) owns the noises now and then, the hours rung and the wild's howls among them.
- `travel/` owns passage actions, travel, journeys, map controllers and world state kept in saves.
- `ui/` owns shared presentation primitives, notifications, HUD, options, text macros and the movie player (`movie.c`: a ring of frames decoded ahead so the sound leads, `docs/video.md`).

Headers live beside their implementation. Only expose what a caller uses.
Folders organize the play layer and follow the same include rules as its root.

The possessions controller lives in `play/items/possessions/`. Its public
header stays at `play/items/possessions.h` so input and painters share the same
read-only view. The controller owns page transitions, modal input priority, and
the frame's dispatch. `dialogs.c` owns prompts, callback handling, queued text,
and notice pagination. Page handlers own their inputs:

- `inventory.c` handles pack and equipment clicks, item use, and trade.
- `sheet.c` and `reading.c` handle character details and readable books.
- `services.c` handles banking, court, dialogue, and shopkeeper menus.
- `spellbook.c`, `makers.c`, and `alchemist.c` handle the spellbook and spell
  shop, spell and item makers, and potion brewing.

The page handlers share transient view state through their private
`internal.h`. Game rules remain in their subsystem modules, and the painters
remain in `apps/gfall/screen/`.

### `apps/`

Each program has an entry point. The GFALL app wires the gameplay layer into
the Win32/Glide frame loop and renders game-specific assets. `main.c` owns the
loop, `boot.c` initializes the app, and `seam.h` is their interface to the
rest of the app and to the host game tests.

- `world/` owns the active level, place heap, arrivals, travel callbacks and encounter art. `world.c` opens, lands in, steps and closes the place; `art.c` has its creatures' pictures (action sheets read as a creature comes near, the art of what may be spawned, the missiles'); `piles.c` its treasure heaps, corpses and dropped piles; `arrows.c` the arrows in flight; `summon.c` the creatures made while playing; `transport.c` the mounts and the ship; `hooks.c` the travel callbacks. `internal.h` is what those files share (the open place, and the calls between them); nothing outside the folder includes it.
- `buildings/` resolves building IDs and names, announces entry and adapts the door gate.
- `people/` connects NPC selection, conversations, services and street guards to gameplay.
- `quests/` adapts quest text, world lookups and placement of quest entities.
- `screen/` composes classic screens and owns pictures, palettes and fonts. Map views,
  possessions screens and first-person overlays have separate presenters. The possessions
  pages are a family of files: `possessions.c` decides when a page is painted again and paints what
  lies over any page (notices, lists, questions); `pageart.c` keeps a page's art while it is up;
  `doll.c` paints the paper doll and the items' pictures; `packpages.c` (bank, inventory, sheet,
  spellbook), `bookpages.c`, `talkpages.c` and `makerpages.c` paint the pages; `hudmarks.c` the
  quests' faces and the spell effects on the world's HUD. `pages.h` is what they share. The canvas
  itself is four files: `screen.c` owns the 320 x 200 canvas, its primitives and the presenter that
  decides what is on it each frame; `screenart.c` reads the art; `chargenpages.c` paints character
  creation; `panels.c` the options, controls, mouse and files panels. `screenparts.h` is what those
  four share (names beginning `scr_`).

A subsystem's `hooks.c` adapts or registers callbacks. Use direct calls
between subsystems for operations such as asking a building for its name.

LEVELFALL and RENDERFALL are diagnostic viewers (`docs/viewers.md`). DATFALL is
the construction set and dfrec is its native data tool (`docs/data.md`).
SPINTRI is the standalone Glide demo.

### Data
Daggerfall's tables are records, not C arrays (`docs/data.md`):
- A table's row struct and `RecSchema` live in the module that uses it.
- `tables/classic.c` and the `classic_*.c` files beside it (by subject: enemies, careers, items, town, magic, quests) hold the original values used to cook MAIN.DAT.
- The record file itself is the engine's (`engine/assets/recfile.c`), and it knows no game.
- `apps/dfrec` reads and makes `.DAT` files. `apps/datfall` is cd-gfall: the tables, the pictures, the characters, the creatures, the items and the world map.

**The engine takes values, the data supplies them.** The engine owns how things work: how weather rolls and blends, how fog draws, how a body walks. Its numbers are defaults, so it runs with no data, and it takes a game's numbers through setters, each with a getter for its default (`weather_set_look` and `weather_look`). The game reads its numbers from MAIN.DAT and the mods, and hands them over (`maindat_apply`). An engine table a game may want to change gets a setter and a getter. A table only the game uses stays in the game.

## Where new code goes

1. Is it about Glide, the window, the card, sound output, or something any game would need? Put it in **engine**.
2. Does it read a Daggerfall file? Put it in **formats**. From here down, each folder is Daggerfall's own, under `src/game/dagger/`.
3. Is it a Daggerfall rule that picks what a place contains or looks like (a table, odds, a swap)? Put it in **tables**.
4. Does it turn files and tables into a Level, or step a loaded world (the stream, townspeople)? Put it in **places**.
5. Is it about the player, the rules of play, a screen, a save? Put it in **play**. The engine never gets a player; it gets the generic part the player needs (a key, a hook, a body's rule) as an engine request.
6. Is it a key, a panel, or a diagnostic for one program? Put it in that program's **apps** folder.

Gameplay data such as creature health, spell costs and weather odds belongs in
the existing records. Fixed format IDs, masks and dimensions belong with the
code that interprets them. Share them through the owning domain's header when
more than one module needs them. For example, `tables/buildingtypes.h` defines
building record IDs for the table and its gameplay consumers, and
`play/ui/canvas.h` defines the classic screen dimensions for presenters.

When a lower layer needs something from a higher one, the lower layer gains a hook, and the higher one installs it.

## Conventions

- **A header defines an interface.** A module may span several C files. Keep local helpers and state private. Document format quirks and dependencies at the interface that uses them.
- **Names** are snake_case, prefixed by the module: `world_load`, `wild_update`, `forecast_set`. Types are `CamelCase`.
- **Lifetimes.** Something that lives for the process is `x_startup` / `x_shutdown` with `mem_keep`. A place's data lives in that place's heap (`docs/memory.md`). Per-frame work is `x_step` or `x_frame`, takes `dt` in seconds, and skips itself while `gfx_paused()`.
- **No Win32 below `apps/` and `src/engine/platform`**, except where the engine guards it with `DF_HOST`. `src/game/` is plain C, so hostcheck builds it. `fnt.c` is the one exception, and `tools/check-layers` lists it.
- **Docs.** Behavior a later edit must keep goes in `docs/` before the commit (AGENTS.md, "Document the change").

## What each program links

The Makefile groups sources by layer: `ENGINE_HOST_SRC` (plain C), `ENGINE_SRC` (plus Win32 and Glide), `FORMATS_SRC`, `TABLES_SRC`, `PLACES_SRC` (together `DAGGER_SRC`), and `PLAY_SRC`.

| Program | Links |
| --- | --- |
| GFALL | engine, all of dagger (play included) |
| LEVELFALL | engine, dagger's formats, tables and places but `fnt` |
| RENDERFALL | engine, `bsa` `arch3d` `texture` `palette` |
| hostcheck | the plain-C engine, all of dagger but `fnt` and play's drawing (`overlay`, `game`), and `tests/` |
| SPINTRI | its own `main.c` alone |
| DATFALL | cd-gfall. The tables, pictures, characters, creatures, items and the map. No Glide. GDI and comctl32 are loaded at run time |

Every executable passes the same PE check (`pe_check` in the Makefile): PE32, 80386, GUI, Windows 4.0, KERNEL32 and USER32 only, glide2x.dll bound at runtime, no P6 or SSE instruction.
