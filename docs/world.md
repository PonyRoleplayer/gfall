# The streamed world (`src/engine/world/`)

A world loaded round the camera, the land laid out a chunk at a time, its ground near and far, its flora, and whatever a game puts on a chunk of its own. Read this before editing `land.c`, `picpool.c` or `world.c`, or before a game opens a world.

The chunk mechanics are `stream.c`'s (`docs/streaming.md`): slots, chunks loaded nearest first and dropped past a ring, the origin moved by whole chunks, the fill under the frame's budget. This module is what turns a game's world into those chunks. It was Daggerfall's (`places/wild.c`, `wildland.c`, `wildflora.c`, `terrain.c`, `wres.c`) until 2026-12-15, when it moved into the engine behind callbacks; Daggerfall's version, with its towns, climates and the map's heights, stays on the branch `dagger`.

## The parts

| File | What it does |
| --- | --- |
| `land.h`, `land.c` | the land: its height (the game's), flats eased in, a chunk's grid of heights and its ground tiles, its near and far meshes, a point's height, slope and tile |
| `picpool.h`, `picpool.c` | a streamed world's pictures: a slot each by the game's key and use, held and released by chunks, read a piece a step through the game's decode, freed past a RAM cap, slots given back |
| `world.h`, `world.c` | the session: opens the stream and the pool, a chunk's steps, the flora, the queries, reload and restart |

All three are plain C with no Glide; hostcheck runs them over a made-up game (`tests/check_openworld.c`), and `make engine-check` builds them for the target.

## The land

**Height.** The game gives one function, the natural land's world y at a world point (`LandRules.height`). It may be anything smooth: a height map sampled with `land_bicubic` (Catmull-Rom over any grid the game reads), `land_noise` (gradient noise 0..1), sums of both. Two chunks agree where they meet because both ask the same function at the same points.

**The grid.** A chunk is `STREAM_CHUNK` (4096) units a side: `LAND_CELLS` x `LAND_CELLS` cells of `LAND_CELL` (1024), heights at their corners, bilinear inside a cell (`land_height_in`, `land_slope_in`). The drawn ground is that bilinear surface, not the height function between corners: a game that puts something on the ground asks `land_height_in` of the loaded chunk (or `world_tile`'s height), not `world_ground`, which is the function itself (the eye's start, a place's level).

**Flats.** A level rectangle (a town, a camp) at a world y (`LandFlat`). The land is its level on it and eases back over `LandRules.blend` units (`LAND_BLEND`, 4096, when 0), smooth at both ends. A cell whose middle lies in a flat is covered (`LandChunk.covered`): the engine draws no ground there; the game draws its own. `land_level` gives a flat a level: the mean of the land over it.

**Tiles.** `LAND_TILES` x `LAND_TILES` a chunk, `LAND_TILE` (256) units a side, a byte each: the record of its picture in the land's tile set (`LAND_RECORD`, 0..63), turned (`LAND_TURN`) and flipped (`LAND_FLIP`). A tile's picture is `LAND_TILE_TEXELS` (64) across a tile, and repeats. Tiles come from a material at each tile corner, by the game's `material` or the engine's rule (`land_material`): water at or under `sea_y`; shore up to `shore_y`, its line ragged by `shore_ragged`, and in patches of a 3-octave noise; rock on the noise's few high patches; grass. The four corners make a tile: their mean material is its ring, their low bits its shape, and the game's marching table (`land_march` from a `LandRing` a ring: the solid records it runs from and to, its three transition records, its saddle, which way round) picks the record and its turn and flip. With no table a tile is its ring's record, 0..3: one picture a material.

**Meshes.** The near ground (`land_near_mesh`) is the uncovered cells' tiles as rectangles of one tile each, as few as the tiles allow, each corner bilinear in its own cell so no edge cracks against a neighbour; triangles grouped by picture slot. The far ground (`land_far_mesh`) is 2 x 2 quads under one picture of the chunk, and a skirt hung under each edge (64 units and twice how far the fine grid bends off the coarse line), so a finer neighbour's edge never shows sky.

## Pictures

A picture is a key the game chooses (32 bits: an archive and record, a hash of a name) and a use: a wall tiles, a sprite is padded or a sheet of frames, so the same key used both ways is two pictures. The pool gives it a slot in the level's images, cutout and glass arrays; the game reads it (`PicSource.decode`, on the current heap, which the pool sets to its own and tracks, so each picture's allocations are freed one by one); the pool builds its chain and its card copy (`texcache_stream_set`, at `PicSource.density`'s texels a unit: walls `PICPOOL_WALL_DENSITY`, sprites 1 by default).

- **In pieces.** `picpool_hold` counts a holder in; `picpool_load` does the next piece: the game's `step` (a file read a piece a call) until it says ready, then the decode, then the chain and card copy. A picture is not drawn until its last piece. A chunk's step is never a whole picture.
- **Held and released.** A chunk holds every picture it draws and releases them when it goes. A picture nothing holds keeps its pixels until the pool's RAM passes `PICPOOL_RAM` (8 MB): `picpool_trim` frees the least recently released first.
- **Slots.** A slot's number may sit in a mesh's triangles, so it stays while anything may keep it. With every chunk gone, `picpool_reclaim` gives back each slot nothing holds; `picpool_crowded` says when fewer than `PICPOOL_SPARE` (768) of `PICPOOL_MAX` (4096) are free and at least that many would come back.
- **Animated walls.** A wall whose `frames` says several takes a run of slots past the last used one; its image's `wall_frames`, `wall_first` and `wall_ms` tell the draw where they are (`docs/sprites.md`).
- **Dynamic.** A picture the game or the world made (a far chunk's ground): `picpool_dynamic`, given back by `picpool_forget`.

## A chunk's steps

Each a call, the stream checking its budget between calls:

1. **Start:** the chunk's heap, the flats that reach it (`WorldSource.flats`, at most `WORLD_FLATS`), its land.
2. **Near:** the near ground's mesh, each tile record's picture registered (`tile_key`, a wall of the pool) and held; then every other record among the chunk's tiles held too, for the far ground's bake (a chunk wholly under flats bakes none). The near ground asks only for the uncovered cells' tiles, but the bake takes all of them and a far quad over a flat's edge shows a covered cell's: until 2026-12-15 a record found only under a flat was never read and baked as index 0, black seen from afar.
3. **Pictures:** the held pictures read, a piece a call.
4. **Far:** the tiles baked into one picture of `WORLD_FAR_SIDE` (128) texels a side, `WORLD_FAR_TILE` (8) a tile, each texel the mean of what it covers mapped to the level's palette (`mip_box_rgb`, `mip_nearest`; with no palette the texel at each box's middle), the small copies kept by slot; the far mesh under it. The bake knows only the land's tiles: under a flat it bakes the land's, not the game's own ground there (a town's paving), and no hook lets a game give its own yet. Daggerfall's baked a town block's own tiles over its cells (the branch `dagger`, `wildland.c`); a game that needs that here needs that hook first.
5. **Flora:** for each tile not under or near a flat (`flora_clear`), not steeper than `flora_steep`, not under the shore, the game's `plant` says whether one stands, its picture's key and its rank; its place in the tile from the tile's hash, sunk a little more on a slope. More than the cap (`flora_max`, at most `WORLD_FLORA`): the lowest ranks stand, the cut at the rank where they fill it, so a chunk is thinned evenly. Their pictures held.
6. **Flora's pictures** read, a piece a call.
7. **Place:** the flora as flats, each its picture's size over its density, drawn within `flora_sight`, its rank its `Flat.thin` (the console's density draws the lowest ranks first).
8. **The game's part**, in its own steps (`WorldSource.fill`, its `WorldChunk.step`), until it says done.

A chunk's first models are the engine's: its near ground (`StreamOut.near_n`) then its far ground (`far_n`); the game's come after, with the rest. The stream's caps are the game's (`WorldSource.caps`) plus `WORLD_GROUND_MODELS` models and the flora's sprites. A chunk going: the game's `drop` with its data, the pictures released, the far picture forgotten, the chunk's heap freed with everything allocated in it. The origin moving: the lamps' pools and the game's `shift`. A chunk in or out: the lamps' pools (`light_stream_changed`) and the game's `changed`.

## The session

- `world_open(src, pics, level, wx, wz, radius, &x, &z)`: the pool and the stream round world point (wx, wz), `level->streamed` and `scene.outdoor` set; the game sets `level->palette` first (the far ground is baked through it), and its sky and sounds as it likes. The point's local x and z come back; its height is `world_ground`.
- `world_update(cam, budget_ms)` once a frame before the draw: the stream's update, the lamps' pools in what the budget left (a quarter of it at least), the pictures trimmed.
- `world_fill(cam)` before a first frame: updates until every chunk in the radius is in and its lamps cut.
- `world_reload(cam)`: every chunk again (the game's `tile_key` answers otherwise: the season turned).
- `world_crowded()`, `world_restart(cam)`: the slots nearly all taken; every chunk dropped, then the game's `WorldSource.restart`, then the slots nothing holds given back (`picpool_reclaim`, and the far ground's small copies forgotten), then the radius read again (hold the frame first). The game's restart is its one moment to let go of slot numbers it keeps without holding them, such as a cache of meshes the chunks share painted with slots (Daggerfall's `wres_meshes_reset`, on `dagger`): a number kept past it may name another picture afterwards. What the game holds (`picpool_hold`) keeps its number.
- Queries: `world_ground` (the land's height function with the flats, any point), `world_tile` (a loaded chunk's tile and drawn height, -1 where none is loaded), `world_land` and `world_chunk_data` (a loaded chunk's land and the game's data), `world_stats`.

## What a game writes

The least: a `LandRules.height`, a `tile_key` that names its tile pictures, a `PicSource.decode` that reads them as `Image`s laid out for their use (a wall's `pot` a power of two, `docs/glide.md`), and a palette in the level. Then, as it grows: a marching table and its own material rule, flats for its towns, a `plant`, and a `fill` for what stands on a chunk (its buildings, its people, its lamps and doors, in the slot's arrays and the chunk's heap), and a `restart` once it keeps pool slots in anything that outlives a chunk. Daggerfall's (the branch `dagger`, `places/wild*.c`) is the full example: the world map's heights, the climates' tile sets and seasons, the towns' blocks, their people and their props.

## Tests

`tests/check_openworld.c`, over a made-up game (rolling land and a sea, one flat, pictures drawn in memory, plants on grass, a game part that counts):
- the land: the game's height; a flat's level on it and nothing past its blend; neighbours sharing their edge; the grid at its corners; tiles with no table and with a table of a set's records; water and shore by the engine's rule;
- the meshes: the near ground on the land's heights, the far ground's quads and skirts, nothing for a chunk under a flat;
- the pool: one slot a key and use, a picture in pieces at the wall's density, acquired whole, trimmed when unheld, slots given back; a wall of several frames taking a run of slots past the last used one, each frame read, held, released and given back with its frame 0;
- the world: the radius loaded, the game's part run on every chunk after the engine's, flora held, the ground off and on a flat, a chunk's land and the game's data, a tile and its drawn height, a walk east past the origin's rebase (the game told, the radius round the camera, the camera's world point kept), reload, restart (the game's `restart` after every chunk let go and before a slot nothing holds is given back, every picture read again), close;
- the far ground over a flat's edge: a flat over one cell, rock only under it, and every far picture baked from its tiles' pictures, the covered cell's too (no texel 0, the rock's all there).

Not yet tested on the target: a world drawn on the Voodoo. Daggerfall's streamed world was (the branch `dagger`); this engine version runs the same steps with the game's parts behind callbacks, and a game on it (the branch `Pony98`) is the first to draw it.
