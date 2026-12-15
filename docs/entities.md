# Entities

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

Things that move about the world on their own, or stand where the game put them: townspeople, a dungeon's creatures; the player later. Read this before editing `src/engine/scene/entity.c`, `src/game/dagger/places/people.c`, `src/game/dagger/tables/enemies.c`, the creatures in `worldfoes.c`, the walking cells in `wildtown.c`, or the entity pass in `drawflat.c`.

The engine does engine things: here is an entity, where it stands, which way it faces, its pictures; it draws it turning as it faces. It does not know friend from foe, or what anything does. That is the game's: the townspeople's walking is `people.c`, a creature's kind is `enemies.c`, and what a creature does about the player is later game logic.

## What Daggerfall has

Two kinds of people stand in a town:

- **Static people.** An RMB block's "people" records: flats with a faction (`person_tag`), standing where the file puts them. They are already drawn, as flats that face the camera, and the use key says whose they are (`USE_TALK`, `docs/interact.md`).
- **Walking people.** None are in the files. The game makes them round the player, by day, and lets them go. This is what fills the streets, and what this note is about. The rules here are Daggerfall Unity's (`PopulationManager`, `MobilePersonMotor`, `MobilePersonBillboard`, `CityNavigation`), read for what they do, written our own way.

## An entity (engine)

`engine/scene/entity.h`: an entity is its feet (x, y, z in the scene's frame), its facing (`yaw`, the camera's sense: 0 looks along +z, a quarter turn along +x), two poses, and its place in the cycle of frames (`phase`). The game owns and moves its entities; the engine reads them once a frame to draw (`Scene.entities`, `Scene.nentities`; an entry with `live` 0 is skipped).

`glow` 1 draws an entity at full brightness, like a luminous flat. The entity
pass changes its tint only when needed and restores the place's tint before
returning. This is a rendering flag, not a light source; the game decides which
sprites emit light. GFALL uses it for spell missiles, bursts and its candle.

`radius` (0, as zeroed, passes through) makes it solid: the walker's body stops at it, and `entity_blocked(scene, self, x, z)` tells a motor whether a step would meet the body or another solid entity (`docs/collision.md`). Its height is its pose's front view (`entity_height`).

What an entity is beyond its picture (`docs/entity-plan.md`), every field 0 as zeroed, which is how entities behaved before them:

- `flags`: `ENT_MOVES` (not static; the game's to say, read nowhere by the engine yet), `ENT_GHOST` (bodies pass through although it has a radius, which still sizes its use box), `ENT_HOSTILE` (the game's friend or foe, stored for it; the engine acts on nothing by it), `ENT_USABLE` (the use ray takes it, by `use`), `ENT_KEPT` (kept by its key although the game made it), `ENT_HIDDEN` (not drawn, not solid, not usable). `entity_solid(e)` is the one test of solid: live, a radius, neither ghost nor hidden. The plan's `ENT_SOLID` became `ENT_GHOST` so that a zeroed entity with a radius stays solid, as before.
- `owner`: the game's word for who it is, never read by the engine.
- `use`: how the use ray takes it (`EntityUse`: `kind` `USE_TALK` or `USE_OTHER`, `reach` from the eye, 0 not by hand; `what`, `tag` and `label` as a `Usable`'s).
- `leash`: a transient's distance from the camera past which it is freed, 0 never.
- `residence`: `ENT_HOME_CHUNK` (as its array says), `ENT_HOME_PLACE`, `ENT_HOME_ROAM`. The plan calls it `home`, but `home` is already where the file put it.

A pose (`EntityPose`) is five views: a picture slot each, each view's size in world units (a record is drawn at its own: a rat side on is twice as wide as from the front), a frame rate, and `right`, a bit a view whose picture faces the viewer's right. An entity has `ENTITY_POSES` of them, `pose[ENTITY_*]`:

| Pose | Shows | Daggerfall's records |
| --- | --- | --- |
| `ENTITY_WALK` | while `moving` is 1 | 0 to 4 |
| `ENTITY_IDLE` | while `moving` is 0 | 15 to 19, a townsperson's one |
| `ENTITY_ATTACK` | as the game's act | 5 to 9 |
| `ENTITY_HURT` | as the game's act | 10 to 14 |
| `ENTITY_CAST` | as the game's act | 20 to 24 (a spell, a bow's first shot) |
| `ENTITY_SHOOT` | as the game's act | 25 to 29 (a bow's second, 475, 489, 490) |
| `ENTITY_DEAD` | as the game's act | a corpse, one picture |

`act` (0 for none) is a pose the game shows instead of the walk or the stand, each frame it wants it; a pose not filled in (no width) is not shown, and the walk or the stand is. `hold` 1 stands the shown pose on `frame` of its sheet, the game stepping it (a swing played once, a body on its last frame); 0, as zeroed, runs its frames at its rate from `phase`. Which act, when, and for how long is the game's: the engine draws what it is told.

A pose of one picture (`slot[1]` 0xffff) faces the viewer whichever way the entity faces: a townsperson's idle picture, a body. An entity with no idle pose (`pose[ENTITY_IDLE].slot[0]` 0xffff) stands in its walking one: a bat, a ghost, a scorpion. `entity_init` zeroes an entity with no picture in any pose (every slot 0xffff); a zeroed one has picture 0 in all of them, which the card's marking of entity pictures would take from the place's walls (`docs/memory.md`). The townspeople and the creatures start with it. Creatures load their walk and stand today (`worldfoes.c`); their other records are the game's to reserve when it gives them motors.

### Its views

Daggerfall draws a walking body from five sides, each a record of its archive: toward the viewer (0), turned a little (1), side on (2), turned away (3), from behind (4), each turned to the viewer's left. The other three of the eight are those mirrored. Which one shows is the angle between where the entity faces and where the camera stands (`entity_view`):

- the yaw from the entity to the camera, and how far the entity's own yaw is turned from it, d, in −½..½ of a turn;
- record round(|d| / ⅛ turn), at most 4;
- mirrored when d is negative and the record is 1, 2 or 3: it faces the viewer's right;
- the other way round for a view whose `right` bit is set. Daggerfall drew a few that way: a rat's standing records 16 to 18, a ghost's and a wraith's side-on record 2 (DFU's `RatIdleAnims`, `GhostWraithMoveAnims`).

Facing the camera, record 0; a quarter turn to the camera's left, record 2; a quarter to its right, record 2 mirrored; away, record 4. A pose of one picture shows it facing the viewer, unmirrored, as a townsperson's idle record is drawn front on. `check_entities` (hostcheck) walks a camera round an entity facing north and checks every view and mirror, a standing pose that turns, each view's own size, a right-facing record, and an entity with no idle pose standing in its walk.

### Drawing

`entity_flat` turns an entity and a camera into a `Flat`: the view's picture slot, that view's size, mirrored or not (`Flat.flip`, which `draw_flat` honours by swapping the texels' left and right), standing on its feet (a flat's point is its middle), and its frames, a sheet of them (`texture_sheet`, `docs/sprites.md`) run at the pose's rate from the entity's own phase. A townsperson walks at 4 frames a second and stands at 1, as DFU runs them; a creature walks at 6, flies at 10, stands at 4 (EnemyBasics). `draw_entities` in `drawflat.c` draws them after the scene's sprites, each one within the visible far and in the frustum, in daylight's sprite colour outdoors. Where its pictures are on the card by distance (a streamed world, or a place loaded whole: `texcache_resident`) it notes each one's: the view shown at the entity's distance, the others four times farther.

### See-through

An entity with `ENT_TRANSLUCENT` in `Entity.flags` is drawn see-through: a ghost, a wraith (2026-12-01, asked by the game for Daggerfall's spectres). Only the look changes: it is solid, used and struck as before.

- **Which poses.** Every pose but the dead one (`entity_translucent`): a body is what is left, drawn whole. FALL.EXE marks the ghost's and the wraith's picture archives translucent, every record (`xn_tex_archive_set_translucent`, `daggerfall-decomp` src/engine/tex.c), and their corpse is another archive, unmarked. A dead pose not filled in shows the walk, which stays see-through.
- **How it looks.** Half of it over what is behind it (`ENTITY_TRANSLUCENT_ALPHA`, 128 of 255): the sprites' cutout state with the constant's alpha times the texel's (`glide_opacity(alpha, 1)`), blended, so its clear texels stay clear. FALL.EXE's own is not a mix of colours: its flat's texel picks a row of a shade table (`xn_shade_build_translucent_table`: row 0 leaves the pixel, rows 1 to 13 darken it, 14 and 15 one colour) applied to the screen's pixel behind, and the decomp notes that span never ran in its recorded play. A half blend is the nearest the card does in one pass; the alpha is the one number to tune.
- **When.** `draw_entity_list` holds each one it would draw (its `Flat`, distance and tint) instead of drawing it, up to `BLEND_MAX` (16) a frame; past that the rest are drawn whole. `draw_entities_blended` draws them after the water's surface, farthest first, so each blends over everything behind it, the water and the others included. The depth test and write are the sprites' own: the order is what lets two that overlap both show. A submerged one is drawn over the surface above it, untinted by it: the one case the order gets wrong.
- **Cost.** One state change for the run and an insertion sort of at most 16; on the Voodoo 1 a blended sprite fills as an opaque one does, its blend reading the frame as it writes. Nothing for an entity without the flag.
- **The game's part (2026-12-01).** `enemy_translucent(kind)` (`tables/enemies.h`) says which kinds: the row's behaviour `ENEMY_SPECTRAL`, the Ghost (18) and the Wraith (23) alone in classic, so a mod's spectral kind is see-through too. Every builder of a creature's entity sets the flag from it and nothing clears it: `worldfoes.c` (a place loaded whole) and `dunstream.c` (a dungeon streamed), and in `apps/gfall/world/art.c` the place's encounter art (`prepare_encounter_art`: rest encounters, quest foes, summons, souls) and the streamed world's (`hold_streamed_foe_art`: the street's and the wilds' encounters, a quest's creature under the open sky). A new way to build a creature must do the same. hostcheck: no creature of the hold or of a dungeon's encounter has the flag but those kinds, and the quest's spectres on Daggerfall's streets have it.

### Before an entity is drawn

`draw_entity_list` drops an entity on its position alone when it is past the far clip or more than `ENTITY_REACH` (1024 units, more than any picture reaches from its feet) behind the camera, before `entity_flat` works out which of its views the camera has. That is an arctangent, 150 cycles on the Pentium, and it was paid for every live entity of the place every frame: all of a dungeon's creatures, and the half of a street's people behind the walker. The exact tests (the far clip by its size, `scene_box_visible`) follow as before for those left.

## Townspeople (game)

`game/dagger/places/people.c`, in a streamed world (LEVELFALL's Stream World). A place loaded whole has none yet: its pictures go up to the card all at once at load (`texcache_upload`), and the people's 54 sheets would shrink every other picture of the town.

### Where they walk

Each block of a town is 64 × 64 walking cells of 64 units (its RMB's automap, 4096 bytes at +2251, row 0 north). A cell is walkable where the automap is 0 (no building, no prop), weighted by its ground tile (`tile_weight`, DFU's): a road 15, grass 12, dirt 6, stone 4, anything else 7, water and its edges 0. A chunk with a block makes its block's cells when it reads the block (`make_nav`, 4 KB in the chunk's heap). **Outside the walls is not walkable (2026-11-25).** A walled city's outer blocks carry, beyond the wall, ground tiles that are none of the city's (an index past the ground archive's records: the wilderness's, which `block_bytes` already replaced by grass for drawing). `block_bytes` now notes them (`Chunk.outside`, one flag a 4 x 4 cell tile) and `make_nav` gives their cells weight 0, so people neither appear nor walk beyond the walls (`wild_outside` answers for a point; tested in `check_dagger.c` that no one stands outside and that no outside point is walkable, though the point sampled near the camera in the test happens to hold none). No flood fill is needed and gates cannot leak: the original's own data says what is outside. `wild_nav(wx, wz)` answers for any world point: the town whose pixel holds it, the block it is in, that block's chunk (`stream_chunk_data`), its cell. Out of town, or in a chunk not loaded, it is 0.

**Where a creature may be put in a town (2026-12-05)** is not where people walk: FALL.EXE's `spawn_point_town` takes a spot whose town map is clear and whose ground tile is no water (`pedestrian_spawn_spot_ok`), outside the walls too and whatever the tile's weight. `make_nav` keeps the automap a bit a cell beside the weights (`Chunk.clear`, `WILD_CLEAR_BYTES`, 512 bytes in the chunk's heap); `wild_clear(wx, wz)` answers for a point and `wild_walkable(x, z)` (a scene point) is the rule, 1 anywhere outside a town's blocks and 0 on a block not yet read. Every creature the open sky puts in a town asks it (`SpawnSpot.allow`, `docs/spawn.md`): the street's and a quest's (`EncounterOutdoors.walkable`), a soul let out (`summon.c`), a load's fighters (`street_restore`).

### Who comes and goes

**The crowd's dice (2026-12-02).** `people.c` rolls on a generator of its own. It is seeded by the game (`people_seed`) after `people_begin` and before the first `people_fill`; GFALL gives its saved dice each time the streets open, so one save draws one street. Left alone (the viewers) it runs on from the program's start.

DFU's population, ten times a second:

- Only a settlement has them: a city, a hamlet or a village (its MAPTABLE type, `worldmap_location_type`). A farm, a temple, a tavern, a wealthy or poor home, a graveyard, a coven or a dungeon's entrance has none; Daggerfall Unity also walks people round its farms, wealthy homes, temples and taverns. That is the game's rule; the engine has its own say over it, the console's `population` switch (`entity_population`): off, none come, and those about go once out of sight.
- A town is near when the camera is within 2500 of its rectangle. Its population is 24 for every 16 of its blocks, 1 to 4 sixteens: 24 to 96 (`PEOPLE_MAX`). Daggerfall has 96.
- By day (6:00 to 18:00), one at most a tick appears on a walking cell no one else stands on or walks to, within `PEOPLE_SPAWN` (6144) of the camera on each axis and `PEOPLE_RECYCLE` (6000) of it (the square's corners reach past that, and one there went the next frame), at the town's level (`wild_ground`).
- Landing (a stream opened, a door back out, `people_fill` at the end of `wild_fill`): the whole population at once, round the camera, ahead of it too, since nothing was seen yet. The town looks lived in from its first frame.
- One goes past `PEOPLE_RECYCLE` (6000), at dusk, out of town, or stuck (more than 4 seeks with nowhere to go). One the game holds (`people_hold_guard`, `people_hold_folk`: a guard of the watch in pursuit, a class folk turned fighter) goes only past `PEOPLE_RECYCLE`: dusk, the town's edge and the stuck count are the walkers' rules, and a pursuit at night must outlive the player turning their back (2026-12-02, `docs/fixed-bugs.md`).
- Never in sight: a person appears or goes only farther than `PEOPLE_POP` (4800) or behind the camera.

**Talking to each other** (2026-11-30, `docs/game-street-talk.md` 4, slice 3a): a fourth motor state, `TALK`. `people_pair` finds two walkers who may talk (on foot, not held, hostile, running or a rider: a held gallop would hang mid-stride; not talking already; within `TALK_MEET` (80) of each other, the nearer within `TALK_START_RANGE` (1024) of the camera; by day in a town), asking the game's callback of each pair (its rests, its pairs noted, its roll). `people_talk_start` stands both where they are, each yaw turned to the other and fixed there (from the side `->  <-`; the camera walks round them, each drawn in the view its angle gives), in the walk pose (`moving` 1) held on `TALK_FRAME` (3, the passing pose with the feet nearest in every look); the close camera does not stop them. A talk ends, and both walk on as from `IDLE`, when the game ends it (`people_talk_end`), when either is scared, held for a fight, laid as a corpse, felled, made hostile or recycled, when the other is gone, or when the camera passes `TALK_DROP_RANGE` (2048): `people_talking` then says -1. `people_talk_point` is the sprite's centre, where its line is read. The talk's code is `peopletalk.c`, beside `people.c`, sharing the pool through `people_internal.h` (`pp_per`, `pp_ent`, `pp_set`, `pp_living`, `pp_talk_end`). Tested in `check_streetlife.c` `street_talk_check`.

**A town's mood** (2026-11-30, `docs/game-events.md` 7.1, 7.2): the game installs `wild_set_mood` (`events_town_mood`), and `town_near` reads the town's `TownMood` when the town changes or the game's day moved a region's events (`wild_mood_serial`). Its `people_percent` scales the count (past the usual only when `festive`, held to `PEOPLE_MAX`); walkers are not taken away when it falls, fewer come. With `armed_percent`, a walker is armed that often in 100, the watch `watch_of_armed` in 100 of the armed, else a rider (`FOLK_RIDER_PERCENT`) or one of the two looks in plate (`FOLK_LOOK_PLATE`, `FOLK_LOOK_SORCERER`); the unarmed are townspeople only. With `armoured` the town's three looks (`folk_of_town`, and so its chunks' pictures, `people_slots`) are the two in plate and one of its own; an armed look whose pictures are not read yet (a chunk built before the war) walks as the watch. An ordinary day's mood is zero and nothing changes. Tested in `check_streetlife.c` `street_mood_check` (about 80 armed in 100, half the watch, no folk out of plate, a war's chunk holding the plate looks).

**Shelter from the rain** (2026-12-03, ours, `docs/game-additions.md` 20, the user's note: half, not empty): while the weather's kind is rain, a storm or snow (`people_sheltering`), the count is `PEOPLE_SHELTER_PERCENT` (50) of what it would be, after the mood's share. Walkers are not taken away, fewer come. Tested in `street_shelter_check` (94 walkers in Daggerfall's sun, 46 in its rain and snow, 94 under an overcast).

**The crowd at the pyre** (2026-12-03, ours, `docs/game-additions.md` 72): a fifth motor state, `WATCH`. Where a loaded block placed the witches' burning stake (`props.c` records it in the chunk, `wild_pyre_near` finds the nearest within `PYRE_FIND` of the camera, asked every second), a walker that comes within `PYRE_DRAW_FAR` (3072) chooses once whether to go and watch: 60 in 100 (`PYRE_WATCH_PERCENT`) turn off their way, each step to the walkable cell nearest the stake (`seek`). Within `PYRE_DRAW` (640), and not within `PYRE_STAND_LEAST` (160) of the fire, it stops, its yaw turned to the stake, the walk pose held on `TALK_FRAME` as a talk holds it, for `PYRE_WATCH_SECONDS` (30), then walks on; at most `PYRE_WATCHERS_MOST` (6) at a time, one who comes to a full crowd walks on, each watches once. The watch, riders, the hostile and anyone running do not go; whatever ends a talk ends a watch (`pp_talk_end` calls `pp_watch_end`), a watcher is not taken for a talk, and the fire gone (the burning ended, the stream rebuilt) sends them on. Tested in `street_props_check` (a crowd gathers in Daggerfall's square within a simulated minute and a half, no more than the most, each facing the stake, and none left watching once the fire is gone).

Who they are: a guard one time in 32 (`PEOPLE_GUARD_ONE_IN`; archive 399: walking records 0 to 4, idle 15); else a man or a woman in one of four outfits of the climate's people. Redguards in the desert and the rainforest (381 to 384, 395 to 398), Nords in the mountains (387 to 390, 392, 393, 451, 452), Bretons elsewhere (385, 386, 391, 394, 453 to 456). Walking records 0 to 4, idle 5.

### How they walk

DFU's motor, cell to cell, north, south, east or west, at 52 units a second (1.3 m/s):

- At a cell it weighs the four next ones (0 for a cell another person stands on or walks to).
- Straight on when that is as good as here; else, four times in five, the best of the four; now and then (2.5%) a random turn instead. Nowhere to go counts a seek.
- A camera that stands still (under 8 units a second) within 100 (2.5 m): they stop, face it, and show their idle picture; when it moves, they walk on.

DFU also casts a ray to the next cell against walls; here the automap already marks every building and prop, so the cells are the walls.

A guard the game has called (`people_hold_guard`) wears the City Watch's walk, idle and attack sprites and moves under the game's combat AI. Everyone else still walks here. A street citizen's health is the game's, 1 (`PEOPLE_CITIZEN_HP`); this module only stores it. A guard marked hostile to the player is not a talk target (`people_in_view` takes the nearest person and refuses when that one is hostile). A killed guard stays in the pool as the human corpse (TEXTURE.380 record 1, `ENTITY_DEAD`) while the player is within `PEOPLE_RECYCLE` of the body. The game releases a vanished guard's combat actor before another pedestrian can reuse the slot. A blood splash is a short-lived billboard in the same pool (TEXTURE.380 record 0), not a person.

### Their pictures

Each archive's six pictures are the stream's (`wres`, sprites, sheets of frames). A settlement's block chunks hold all of its climate's (`people_slots`: the four outfits of each gender and the guard's, 54 pictures) and read them with their own pictures, under the stream's budget, a part a call (`docs/streaming.md`, A chunk's contents): the first of a town's chunks to come in range, at the stream's edge, reads them, long before anyone is near. People hold the sets they wear too, and let them go once the camera has left the town and everyone has gone, so the RAM cap can free them when the chunks have gone as well. A set not read yet (population turned on in a town) is read a part a frame (`load_one`). A city of four outfits a gender and a guard is 54 sheets of 256 × 256: about 4 MB of pixels and, since cutout chains are kept from half size (`docs/memory.md`), 2.3 MB of mip levels.

On the card they are sprites, so they come first: the residency manager sharpens sprites before walls and takes room from farther walls for them (`docs/streaming.md`, The card). Every view of a person is its own picture. The draw notes the one shown at the person's distance and the others four times farther, two levels down, a sixteenth of the bytes: a view not noted is the first the card frees, and a turn landed on its 8 × 8 copy, a blob; all noted at full size, two people close took most of the card. A turn shows a quarter-size view for a frame or two, then the sharp one.

Sprites are point sampled (`spritepoint`, on by default), crisp texels as Daggerfall drew them: a townsperson is 110 texels tall and fills 300 pixels at arm's length, and bilinear filtering smeared each texel over three.

### Picking a townsperson

`people_in_view` uses the supplied camera ray, including pitch and a classic
cursor's pointed direction. It intersects each live person's vertical plane,
checks the 32-unit half width and `entity_height`, and chooses the nearest one
within reach before the first model wall. There is one wall cast per activation,
no per-person square root and no work while the cursor merely moves. A ray above
a head, below the feet or through a house cannot start talk.

### With the stream

The people are local to the stream's frame: the origin's move moves them (`people_shift`, from the stream's shift). `people_update(cam, secs)` runs once a frame before the frame draws (LEVELFALL's stream hook), after the stream's update. Not while the world stands still (`gfx_paused`: the console is open, and the frame runs none of the world then): before, the people walked on behind the console and stood somewhere else when it shut. The stream's loading goes on under it. LEVELFALL's place panel shows how many walk now.

## A dungeon's creatures (game)

`game/dagger/tables/enemies.c` and the creatures in `worldfoes.c`, for a dungeon loaded whole (LEVELFALL's indoor rows, GFALL's hold). The rules are Daggerfall Unity's (`RDBLayout`, `EnemyBasics`, `RandomEncounters`, `DaggerfallMobileUnit`), classic's where DFU recreates classic.

### Where they stand

An RDB block's editor markers (archive 199, `docs/dungeons.md`) place them: record 16 a fixed creature, record 15 a random one. The marker's resource bytes say the rest:

- A fixed one's kind is the low byte of `id` (FactionOrMobileId; the high byte is garbage in Daggerfall's files). 99 is no creature. A woman of a class when `flags` has bit 1 and not bit 2, a man with bit 2, a coin with neither.
- A random one takes its kind from its slot (`flags`' low byte; 0 picks one of 1..6) in the dungeon's draws. Classic seeds its rand (Watcom's, as the face archives) with the location id, and draws 256 kinds from the dungeon's encounter table (by `Dungeon.dungeon_type`) and 256 from the underwater one. A draw is near the player's level four times in five, else from the table's start, so a level-1 player meets the first six of each table. There is no player yet: level 1 (`FOE_LEVEL`). A class's gender is a coin.
- A block's water level is its start marker's (record 10) sound byte, 8 units a step down, 0 for none. A random marker below it draws from the underwater table. A slaughterfish, a dreugh or a lamia is left out where there is no water, or its marker more than 20 above it.
- `action` 99 is passive: it attacks only when attacked. `world_entity_kind` reports it with the kind; what it means is the game's.

The kinds are Daggerfall's mobile ids: 0..42 monsters (archive 255 + id, but for the horse, 39, which has none, and the other dragonling, the dreugh and the lamia at 295..297), 128..146 people of a class (a man's archive and a woman's, 475..490; the city watch 399). The kinds and the encounter tables are records: the `ENEM` and `ENCT` tables of MAIN.DAT and of any mod over it (`docs/data.md`), with EnemyBasics' full stats. `enemies.c` holds the rules, and `classic.c` holds the numbers only for cooking MAIN.DAT. A mod's kind past 146 is placed like any other wherever a table or a fixed marker names it.

Privateer's Hold, a human stronghold, has 42: 14 rats, 6 giant bats, 3 imps, 2 bears, an orc, 3 skeletons, 4 rogues, 3 thieves, 6 archers. The draws are seeded by the location, so they are the same every load.

### Their pictures and poses

Walking records 0 to 4 at 6 frames a second (10 for a flyer); standing records 15 to 19 at 4, for a kind that has them. One that does not (an imp, a bat, a werewolf, a harpy, a wereboar, a ghost, a scorpion, a wraith, the dragonlings, the water dwellers) stands in its walking pose. DFU's exceptions: a woman of archive 483 (a thief, a bard, a burglar, an acrobat) stands turned a little in record 11, as her 16 is broken; the rat's and the ghost's mirrored records, above. Each record is a sprite picture in the place's table (`place_image`, `make_sheet`), sized as a flat is (`texture_extent`).

A record whose frames do not fit one 256 sheet stays on its first frame: 51 of the 725 creature records (the zombie's, the liches', the scorpion's, the dreugh's and the lamia's walks, a few views of the mages and spellswords). Half-size cells would fit them, at half the sharpness.

In a dungeon streamed by block (`dunstream.c`, which the game plays), each creature also has its acts: an attack, records 5 to 9 (`ENTITY_ATTACK`, its frames held and stepped by the game, `foes.c`), struck, records 10 to 14 at 10 frames a second (`ENTITY_HURT`, its five frames in half a second, mirrored as its walk), and its body, `corpse_archive`/`corpse_record` of its ENEM row, one picture facing every viewer (`ENTITY_DEAD`). Their pictures are held with the block's. A record that is missing leaves that pose empty, and the creature still stands. `dunstream_kind` names a streamed creature's kind and sex from its key. What the game does with them is `docs/game.md` (Combat).

On the card they are not sent at load: the hold's creatures wear 100 pictures, 8.7 MB at full size. They go up by distance from a reserve the load's budget leaves (`docs/memory.md`).

Nor are they read at load. A creature's archive is its whole TEXTURE file, and a class's is 300 to 440 KB, of which it wears ten records: the castle's creatures were 6 MB of its 7.5 MB of files and 2.3 s of its load on the 233 (the host's time ×40). At load each creature's picture slots are only reserved (`reserve_image`: its archive and record, no picture), and it is not drawn (`live` 0). `world_creatures_step(world, cam, radius, budget)` reads them, the nearest creature first: its file a 32 KB piece a call (`texture_file_step`), then each picture decoded, laid out as a sheet or padded, and put on the card by distance (`texcache_resident_add`); with all of them read, each view gets its size, it stands on its floor, and it is drawn. LEVELFALL and GFALL read those within a block (2048) of the landing before the first frame, then the rest a little a frame, in what the frame leaves (LEVELFALL's stream budget; GFALL 2 ms), while the world is not paused. The castle reads 38 of its 128 at the door (0.65 s on the 233, 3.4 MB); the world's own load went from 3.0 s to 0.7 s. The residency keeps its 512 KB for creatures still to come, whose sizes it cannot know yet.

### Standing

A flyer (an imp, a bat, a harpy, a dragonling) or a ghost or wraith hangs where its marker is, the marker its middle. The rest stand on the floor under the marker: a ray from 8 units above it, 120 down, against the place's models (DFU's `AlignControllerToGround`, 0.2 m and 3 m); with no floor there, the marker is its middle. Each faces one of eight ways, and starts its frames, by where it stands. They stand still (`moving` 0): what a creature does is later game logic.

`world_entity_count`, `world_entity`, `world_entity_kind`; `world_as_level` gives them to the scene. LEVELFALL's place panel shows how many.

## Tests

`check_stream` also lands at noon: 96 people out before any update, 54 pictures read by the chunks, some of them ahead of the camera in sight.

`check_entities` also: an attack shows its own pose and turns as the walk does, at its own rate; a hurt pose not filled in leaves the walk; a body faces the viewer and its held frame reaches the sprite; `entity_init` leaves no picture.

`check_entities` (engine): the eight views and their mirroring, a turned entity seen from the front, an idle one facing the viewer, a standing pose that turns, a right-facing record, no idle pose. `check_enemy_rules` (dagger): a fixed marker's mage, a woman, passive; kind 99 and the horse placed by none; a slaughterfish in a dry block, 30 above the water and at its surface; a level-1 crypt's random markers, dry and under water, within their tables' first six. `check_hold_creatures`: the hold a human stronghold, its 42 creatures and their draws, every one with its views and its kind's standing pictures, those that walk on a floor, every one drawn on its feet; the hold's picture test counts their 100 pictures apart from the load's budget. `check_stream` (dagger): Daggerfall is a city and the hold's outside no settlement; Daggerfall at noon fills to 96 people, every one on a walking cell at the town's level, drawn in its picture, walking; with population off they go and none come, and on again they come back; at night they go, out of sight, and none come.

## Not yet

- Static people as entities (they stand as flats: no turning).
- Using a walking person (talk) is the static people's only. Collision is done: an entity with a radius stops the walker (`docs/collision.md`), and the townspeople, 12 units round (`PERSON_RADIUS`), wait when the body or another person is in their next step (`entity_blocked`).
- People in a place loaded whole.
- What a creature does: its spell and shot records (20 to 29). The game's. Its attack, struck and dead poses, and its motor (`docs/game.md`, Creatures awake), are built in a streamed dungeon; a place loaded whole (`world.c`) has none of them yet.
- **GFALL's action sheets in a place loaded whole (2026-11-28).** The game's adapter (`apps/gfall/world/art.c`, `hold_creature_art`) reserves a slot for each action sheet of each kind placed there (attack 5..9, struck 10..14, cast 20..24, shoot 25..29, the corpse: up to 21 a kind, none for a record its archive lacks) and reads none at the door: every kind's at once were most of a castle's memory (Castle Daggerfall 40.1 MB of place heap at the door, 11.8 MB now with the raw pixels given back and the TEXTURE files under a 2 MB cap; the hold 29.8 to 9.5). `hold_action_art_step` reads one a frame, a file piece or a picture, for the creature nearest the camera that lacks any within 2048 units, in a frame the world's own walk and idle reader had nothing to read; the attack first, then the corpse (a dead creature's corpse before all). The sheet goes on the card through `texcache_resident_add` and its size into every copy of the poses that show its slot (the world's entities, the game's, the encounters' models, the spawned). Until its sheet is in, an act shows the walking or standing pose (`entity_pose`). Before a place's first frame `seam_prime` reads, under the loading screen, the walk and idle sheets of every creature within `HOLD_ART_RADIUS` and the action sheets of those within `HOLD_PRIME_RADIUS` (1024: the ones that can reach the player first), and while a page or a message stops the world the reading goes on (`seam_idle_load`), so play's first seconds read nothing. A corpse that is there when the place opens (a placed creature's, a kept encounter's) is read with the place. Encounter kinds that no placed creature shares are still read whole at the door. Tests: `check_combat`'s creature poses wait beside each human for its sheets and compare them; the reload tests hold the corpses; the world suite sees sheets waiting at a castle's door.
- **A game's sheet is made by asking `texture_sheet`, never the picture (2026-12-01).** `Image.frames` is 0 as `texture_load` gives a picture and is set by `texture_sheet` alone, which answers 0 for a record of one frame (the caller pads it then, `texture_pad`). `art.c` tested `image->frames <= 1` first, so every picture it read was padded as one frame: no swing, flinch, cast or shot was animated in a place loaded whole, and an encounter's creature slid on its first walk frame. `tests/check_combat.c` (`creature_poses`) holds a human's attack and hurt poses to their records' frame counts.
- Creatures in a house (DFU's random encounters by building) or in the wilderness at night; a dungeon of a streamed world (an indoor row opened from Stream World is a place loaded whole, and has them).
- The player as an entity.

## Treasure and dropped piles

In a dungeon streamed by block, a slot's entities are more than its creatures: its heaps of treasure (random markers and TEXTURE.216 flats), and `DUNSTREAM_SPARES` spare entities, not drawn until the game puts one down as a dropped pile. They are one picture facing every viewer, with no radius, so nothing stops at them. `dunstream_kind` is -1 for them, so what looks for creatures passes them by. What they mean is the game's: `docs/game.md`, Loot and the inventory.

Under the open sky (`play/items/ground.c`) a dropped pile is a spawned entity, the nearest `GROUND_VISIBLE` drawn. A creature slain in the street or the wilds lays its things in a ground pile where it fell (`street_died`), and its corpse lies there too: FALL.EXE has the corpse alone, the creature itself holding its things (`func_0002ECBE.c`, `click_corpse`). So `ground_cover` names the body a pile lies under, and while that body lies within `GROUND_COVER_REACH` of the pile, dead and drawn, the pile has no picture of its own and the use key meets it at the body (half the dead picture's width, from its middle), as a corpse: Info names it. Once the body is gone (the street let it go, the place was left, a load: bodies are not kept, nor the covers, `GROUND_COVERS` at most) the pile is drawn again, so nothing is lost from sight. Until 2026-12-04 the pile was drawn beside the body, an urn of gold beside a ghost's bones. Tested in `check_world.c` (`check_open_sky_body`).

## Creature pose archives

`world_entity_archive` exposes the exact archive reserved for a creature's walk,
before its pictures finish streaming. The app adapter uses this same selection
for hurt, melee and ranged poses; it must not guess the archive again from class.
Human male/female archives are adjacent but have different ASCR scripts. GFALL
selects the script from that archive's original texture kind and shares combat
pictures only between creatures with the same kind and archive. Original ranged
scripts may select record group 20 or 25, so both groups must be available.

## The registry

`engine/scene/ent.h`, `ent.c`: every entity in a place under one id (`docs/entity-plan.md`, steps 2 and 3). Three kinds of storage read the same to every engine walk (draw, the texture notes, a body's push, `entity_blocked`, `spawn_find`'s crowding, the use ray):

- **The place's own array**, `Scene.entities`: a builder's (a dungeon loaded whole) or the stream's slots (a block's creatures). The registry never owns it, only names its entries (`ENT_SCENE_MAX`, 2048, get ids).
- **Ranges** a game registers beside it, `ent_register_range(scene, first, n, residence)`: arrays of its own it wants drawn, solid and named, up to `ENT_RANGES` (8) of `ENT_RANGE_MAX` (256). `ent_unregister_range(first)` drops one.
- **The transient pool**, `ENT_POOL` (64) entries at fixed addresses: what is made while playing (`ent_add`, freed by `ent_remove`, its `leash` or the place's close). `spawn.h` is a wrapper over it (`docs/spawn.md`).

`ent_lists(scene, out, cap)` hands a walk those arrays, at most `ENT_LISTS`; free entries are not live and are skipped as before.

An `EntId` is the entry's index plus one in its low 16 bits (the pool first, then the scene's entries, then a window of 256 for each range slot) and the entry's generation in bits 16..23. A generation moves when the entry holds something else: a pool add, a stream slot filled or emptied (`ent_renew`, from `stream.c`), a range registered or dropped, another place. An id kept after its entity went reads as gone (`ent_get` answers 0), so a game needs no callback.

- `ent_get(id)`, `ent_id(e)` (an address in the registry's storage to its id), `ent_by_key(key)` (a walk, for events), `ent_next(i, &id)` (every live entity, a pool entry while in use), `ent_count()` (the pool's).
- `ent_place(scene)`: scene is the place; `ent_frame` (from `draw_frame`) does it each frame, so a game's ids work from the first frame. A test or a builder that wants ids before then calls it.
- The pool and the ranges belong to the scene and heap epoch they were filled under: any call that finds the epoch moved drops them, and an add or a range into another scene empties the pool first. `ent_clear` (a stream's open and close, `spawn_clear`) drops both.
- `ent_shift` moves the pool with the stream's origin. An array's entries are their owner's to move.

### Use

An entity with `ENT_USABLE` is taken by the use ray as a usable is (`interact_cast`, `docs/interact.md`), so a person need not be a flat turned into a `USE_TALK` usable any more:

- **Its box:** its radius round its feet, or half its pose's front width with no radius, from its feet up its pose's height (`entity_height`).
- **How far:** `use.reach` from the eye, and never past the first wall. 0 is not usable by hand.
- **Who wins:** the nearer of it and any usable. `UseHit.entity` is its `EntId`, and `usable` is -1. A game that reads only `usable` sees nothing usable, so nothing changes for it until it sets `ENT_USABLE` and reads `entity`.
- **The use:** the use key's frame (`interact_frame`) calls `interact_use_entity(scene, id)`, which hands the id to the game's `EntityUseHandler` (`interact_set_entity_handler`). The game finds who it is from `ent_get(id)`: its `use.what`, `tag`, `label` and `owner`. With no handler, the use is logged.
- **Ids:** only an entity of the registry's place is taken, since the game must get an id (`ent_place`; `ent_frame` does it each frame).

`check_entity_use` (hostcheck): on a floor with a wall at x 200, a ray along +x takes a usable entity at 100 (84 units, its radius before it); not past its reach, not behind the wall, not hidden; a usable box in front of it wins, and one behind it loses; the handler gets the entity's id.

### The near-gather

A body's push (`body.c`) and `entity_blocked` used to walk every entity for every step: about 24 minds × 600 entities in a full streamed dungeon, an estimated 2.5 ms on the 233 (`docs/entity-plan.md`, 7; not measured). They now ask `ent_near_solid(scene, x, z, r, out, cap)` for the candidates near, and test each by their own rule as before.

- **The grid:** every entity with a radius (live or not, so one becoming solid is still found), by the 512-unit ground cell its feet stood in, hashed into 256 buckets. A query reaches `r`, plus the largest radius, plus `GRID_PAD` (256 units, what an entity may move between builds), and hands back each entity of the cells it covers once.
- **When it is built:** at the first query after `ent_frame` (each frame, from `draw_frame`), and again when the pool, a range, a renewed slot or the scene's array (its pointer or its length) changed. `ent_regather()` asks for it too: a game that moves entities far with no frame between (a long rest stepped in a loop) calls it first.
- **When it is not used:** before the first `ent_frame` of a place (host tests step bodies with no frames), with fewer than 32 entities with a radius (walking them is as cheap, and never stale), when more than `ENT_IDS` have one, when a query spans more than 6 cells across, or when more than the caller's 128 candidates come back. The callers then walk `ent_lists` as before.

`check_near_gather` (hostcheck): 500 entities over 20000 units, 200 steps tested before the first frame and after it give the same answers, about two in three blocked, and a gather round one hands back fewer than 20.

### Kept

A keyed entity the game made, not the file, survives its chunk dropping and a save (`docs/entity-plan.md`, step 8):

- **What counts:** a pool entity with `ENT_KEPT` and a key. A file's entity needs nothing new: its builder makes it again and `keep_restore` applies its row. An entity in a game's range is its owner's to keep.
- **The row:** the keep row is the whole entity. It holds its feet in the place's frame, facing, dead, act, hold and frame, as for any entity. It also holds `made` (1 filed under a stream chunk `cx`, `cz`; 2 filed under its place), `residence`, `flags` and `owner`. The game's bytes stay the game's.
- **A chunk drops** (`ent_chunk_dropped`, from the stream's `drop_slot`, only when the keep is being saved): each kept made entity standing in it is written, filed under that chunk, and freed, roaming ones included. An `ENT_HOME_PLACE` one is never dropped with a chunk.
- **A chunk fills** (`ent_chunk_filled`, after `keep_restore`): every row filed under it is offered to the game's `EntityReviveHook(row, out)`. The hook fills in the look (poses, size, radius, use, leash, live) from `row->key` and `row->owner` and answers 1; the engine puts it back where it stood, as it was, into the pool. The hook answers 0 for a row of another place: the stream does not know which place it streams, and the game does, from `row->key.place`. A row whose key is already in the registry is not revived twice. With the pool full, the row waits for the next fill.
- **Now:** `ent_keep_now(scene, chunk, ox, oy, oz)` writes every live kept made entity without freeing it: under the chunk it stands in when `chunk` > 0 (`stream_keep_now` calls it before a save), or under the place when `chunk` is 0 (a place loaded whole, before the game leaves it). `ent_revive_place` offers a place's rows when it is built again.
- **Saves:** rows stay in the table while their entity lives, so a save holds them. GFALL's `KEEP` record carries the new fields. GFALL's codec writes `Keep` field by field, so it must add them to carry kept entities across a save.

`check_kept_entities` (hostcheck):
- A kept hostile standing in chunk 2,0 is filed and freed when the chunk drops; a place-resident one and one in the next chunk stay.
- It comes back at its place-frame position less the new origin, with its facing, act, owner, flags and the hook's leash, and only once.
- Another place's row is declined.
- A whole place kept, its rows through a save and its pool emptied, revives all three.

Leash applies to the pool only. A range's or the scene's entry goes with its array. `residence` and `ENT_KEPT` decide what is kept (Kept, above).

`check_registry` (hostcheck) gives ids to a scene's own entries, a range's and a pool entry; walks them all once; renews one entry and keeps the others; drops a range and its ids; removes a pool entry; and forgets every id on a new heap.

## Spawned while playing

Entities made after the place was built (a quest's ambush, foes in the wild) are a pool of the engine's beside `Scene.entities`, drawn and solid as these are: `docs/spawn.md`.

## Building people as entities (entity plan step 5)

A person in a building (an RMB people record, or a flat a game's `world_set_people_hook` added) is no longer a flat with a talk usable. As `wld_paint` (`places/worldpics.c`) places a flat's picture, a flat inside a building (`PLACE_INSIDE`) that carries `FLAT_PERSON` becomes an `Entity` in `World.pers` and is not kept as a flat:
- static, `ENT_USABLE | ENT_GHOST` (not solid, its use box a circle of `PEOPLE_RADIUS` 24 round its feet), `ENT_HOME_PLACE`, live; one idle picture (the flat's own slot, already read), drawn facing the viewer;
- `use` = `USE_TALK`, reach `TALK_REACH`, `what` the faction, `tag` the flat as `(file << 7) + image`, `label` "person"; `owner` the flat's tag (a quest person's marked tag included).
`world_as_level` registers `World.pers` as a range (`ent_register_range`, residence place), so the registry draws and uses them; they are not in `Scene.entities`, which stay the creatures. `doors.c` makes no `USE_TALK` usable for an inside any more (a town's still do: step 6 and 10). The games: `interact_set_entity_handler` (GFALL's `on_use_entity`, LEVELFALL's `lf_use_entity`) and GFALL's `activate.c` take a hit with `hit.entity`, make the `Usable` the old path knew (`doors_entity_usable`) and answer as before, so `person_used`, `talk_used` and the quest persons' tags are unchanged. A game's hook that adds or changes flats still works: its flats are turned into entities by the same paint.
Test: `check_play`'s armorer's inside has its people as entities that are live and not solid, with the faction and face the file has.

## Load hooks (entity plan step 6)

`places/entbuild.h` is the game's say in who stands in a place as a builder makes it. `world_set_people_hook` (flats) is gone.
- `entbuild_set_hooks(EntityBuildHook change, EntityAddHook add)`. For each person a builder made, `change(b, e)` may change it (its picture, its owner and use, where it stands) or return 0 to drop it; then `add(b, out, cap)` writes the game's own and says how many. `EntBuild` says where (`place`, the chunk, the town or dungeon's `region` and `index`, a building's RMB `block` and `record` or a dungeon's block with record -1), `nth` of `count`, where the first stands (`has_first`, `first_*`), and `file_id` (the original's object low word, 0 until the town's numbering is replayed: step 7's note, quest-places-and-start.md 8).
- While a hook runs: `entbuild_slot(file, image, ...)` places a picture of the place (a building's: read and placed before the images are finished; a dungeon block's: held by the chunk, sizes set when it is placed), `entbuild_marker_nth(record, n, ...)` is the building's or block's n-th editor marker (199.11, 199.18), `entbuild_person(out, file, image, tag, x, y, z)` makes a person as the building's own are (`entbuild_make_person`).
- **Builders**: `worldfoes.c` (`wld_run_entity_hooks`) after its flats are placed (a building's inside: people are the RMB people records; a whole dungeon world only gets the add hook), `dunstream.c` once per block before its pictures are held (`ask_people`: the add hook, the pictures held with the block's, placed with the creatures on the floor under their point). `wildtown.c` (a town's chunks) is not hooked yet: its people are flats and street people, step 10.
- **The games**: GFALL's `quest_people_add` (beside the first person, else a marker); GFALL's `quest_people_change` and `quest_people_add` (a quest person of a building type takes over the building's person its seed picks, the others stand on a marker or beside the first person).
- Tests: `check_play` (a hook changes one of the armorer's people and adds one), `check_dagger` (an add hook's person on the hold's quest marker in the stream's slot, live and usable).

## Dungeon people (entity plan step 7)

- **What they are**: an RDB flat whose action byte (resource +10) is 29 is a person, a castle's resident (79 of them in the game's blocks: archives 178, 183, 184, 334, 346 and 357, in `S0000020`, `40`, `41`, `70`, `80`, `81`, `160`, `180` and `205`). Its faction is the flat's FactionOrMobileId (+4; 0 reads as 510). `rdb.c` tags the flat `FLAT_PERSON | faction` (`RDB_ACTION_PERSON`); nothing else about RDB flats changed.
- **How they are made**: a whole dungeon (`worldpics.c` `wld_paint`) and a streamed block (`dunstream.c` `ask_people`, once per block before its pictures are held; placed with the creatures by `place_people`, on the floor under the flat's centre) make each a static, usable, not solid entity as a building's people are (`entbuild_make_person`), and call the load hooks for it (change, then add). `doors.c` makes no usable for them. The slot's entity room is 96 (`CAP_ENTITIES`, was 64).
- **Hooks**: `entbuild_marker_nth(-1, n)` is the block's n-th quest marker of either record; `EntBuild.source` is `ENT_SRC_PEOPLE`.
- Tests: `check_dagger` (Daggerfall's castle loaded whole has its residents as live, usable entities with a faction; the hold has none; an add hook's person on the hold's marker in the stream).

## GFALL's encounters as kept entities (entity plan step 9)

`play/combat/encounter.c`: a rest encounter and a quest's foe in a dungeon are pool entities with `ENT_KEPT | ENT_MOVES`, `ENT_HOME_PLACE`, the place's key (`key.place` the dungeon's, `key.thing` `0x80000000 | serial` for a rest, a quest's own for its foes) and an owner that packs what they are (kind, picture archive, frame rate: `owner_of`). Leaving the place or saving calls `encounter_capture` = `ent_keep_now(scene, 0, 0, 0, 0)`; opening the place calls `ent_revive_place`, and the game's revive hook rebuilds each row's look from its key and owner (`revive`) and `adopt_all` gives the new entities their minds (`dungeon_add`; `dungeon_has` says whether one has one). The eight at once stays a cap (`kept_here`). GFALL's saved actor table (`EncounterState.actor`) is no longer filled, only kept in the layout so a save's bytes stay as they were; the six rolled choices and the serial stay. Schema 17: the keep rows' `made`, `residence`, `flags`, `owner`, `cx` and `cz` are written after everything else, a record per row (`save.c`), and a made row is judged (`kept_row_valid`: kept, a high-bit key, an owner of a kind with its own archive). The Hold's saved-corpse test and `check_encounter` run through it.

## Class folk (2026-11-25)

**What can be struck (2026-12-02).** A blow, an arrow, a spell and the use ray reach a creature or someone of the street through the old tests round its middle or through what its picture covers as the striker sees it (`dungeon_picture_half`, `dungeon_picture_ray`, `play/combat/dungeon.h`): a rider's picture is far wider than a walker's, and only its middle could be struck. The body that walks and blocks is unchanged (`FOE_BODY_RADIUS`): a rider can still be walked close to. The engine's use circle for talking to a peaceful rider is unchanged too (`PEOPLE_RADIUS`).
About one pedestrian in five (`FOLK_PERCENT`) is a class person or a rider, in peace: ours, neither FALL.EXE nor Daggerfall Unity walks them in the street (their pictures are the class creatures'; daggerfall-decomp/docs/class-folk.md). Three looks, each a woman and a man (the odd archive is the woman): 485/486 (Mage, Healer), 483/484 (Bard, Burglar, Acrobat, Thief) and 489/490 (Battlemage, Nightblade); and two riders, 491 and 492 (a horse and rider, a creature id the shipped data never spawns; at a horse's pace, `RIDER_SPEED_FACTOR` 2.125 (the player's own ride over a walk: DFU and move.h); no idle: a rider never stops). Walk is records 0..4, idle 15. They add 8 archives of 6 pictures to a town's people (`PEOPLE_SLOTS` 102). They talk as any townsperson. Struck by a swing they turn into the creature of their class (a rider: class 16, the Warrior) at the player's level where they stand (`people_hold_folk`, `street_turn`): hostile, the class's gear, the ordinary class AI, and the swing that turned them lands on them too (`dungeon_turned`). In peace that blow is an assault that only the one struck answers (`street_assault`; `docs/game-events.md` 8.4, the user's rule of 2026-11-30): nothing is noted, the watch is not called, the street does not run. Killed, murder when seen (and the Dark Brotherhood's count), the body laid with its gear and the class's loot (the corpse pile rolls the class creature's loot table, seeded by its place, so a reload does not re-roll). In FALL.EXE only a melee swing reaches a pedestrian; here anything that hurts counts (the user's rule): the player's arrow and a spell's missile find the nearest pedestrian on their path (`dungeon_street_ray`, `ARROW_STREET_RADIUS`), a burst catches every one in its radius (`dungeon_street_area`, folk first turned so the spell reaches them as creatures), and a struck folk turns (the arrow or spell then lands on it) while a citizen falls (murder when seen, as a swing). Tested in `folk_checks`. **A killing** (a citizen struck, or anyone of the street killed, the watch included: `street_killing`) turns every class folk within `STREET_SIGHT_RADIUS` (the scare radius) of the player who can see the player (`street_sees`) into its class, nearest first, while the street holds no more than `GUARDS_CREATURES_MOST` fighters (`street_rally`); then the street runs, and when the killing was seen murder is noted (not for a guard: killing the watch is no legal crime here) and the watch is called once the body is down. **A guard of the street struck** (archive 399, once skipped by every blow) becomes the watch's fighter where it stands (`street_enlist`) and takes the blow; the assault is noted, the guard being the witness and the law, so the surrender it offers leads to a court for a real charge, and nobody else is called. The patrol's recognition (`street_recognize`) still has another guard within 512 who sees the player join a guard's fight: the one exception to the one struck alone. **At war** (the town's mood `armoured`: a war declared, ongoing or lost, `docs/game-events.md` 8.4) it is the whole gang: an assault or a killing turns every guard (as the watch's fighter) and class folk in sight at once, nearest first, held to the same cap (`street_rally(1)`); an assault is noted (the watch is in it), the watch is called and the street runs (`street_assault`, `street_at_war`). Tested in `street_mood_check`. Tests: `folk_checks` (the assault alone, the killing's onlooker turned and a far one not, the guard struck), `street_checks` (a citizen killed: the onlooker turned, the street running). Tests: `check_dagger.c` (the share, men and women, a class each) and `check_world.c` `folk_checks`. A rider that turns takes `RIDER_WEIGHT` (1500, the horse's: `dungeon_set_weight`) for knockback; the original gives it a rat's 2, a bug not kept. Not built: the folk fleeing, and the three more looks (the armoured fighters).

**Looks and riders by town (2026-11-29, ours).** The pictures have seven looks (the three above and the armoured ones: Sorcerer 477/478, Rogue and Assassin 479/480, Archer and Ranger 481/482, Monk, Barbarian, Warrior and Knight 487/488) and five riders (491..495). In FALL.EXE none of them walks a street: the armoured looks are the class creatures of dungeons and the wilds, and the rider (creature 147) is in no table at all (DOCUMENTER, class-folk.md). A town shows three looks and two riders, drawn by the town's own number (`PEOPLE_TOWN(region, index)`, `folk_of_town` in `places/people.c`): its chunk holds the pictures of eight folk archives as before (`PEOPLE_SLOTS` is unchanged, so the card and the stream's budget are too), the same town always shows the same folk, and towns differ. `people_slots` takes the chunk's own town; the people made on the streets use the draw of the town the camera is near, asked of the map only when that town changes.

**Fleeing (2026-11-29, ours).** Neither FALL.EXE nor Daggerfall Unity has its townspeople react to a crime or a drawn weapon (DOCUMENTER, ai-social-math.md, Fleeing: a creature only ever approaches, and DFU's one back-step is an optional enemy AI). At the user's word the street's people run from a fight: a blow struck at a person of the street, or one killed, sends everyone within `STREET_SCARE_RADIUS` (1536) of it running for `STREET_SCARE_SECONDS` (10) (`people_scare` from `apps/gfall/people/street.c`). A person running takes at each cell the walkable one farthest from the point (`seek`), at `FLEE_SPEED_FACTOR` (1.75) of their pace, and does not stop to face the player; the watch, whoever is held or hostile, and the dead do not run. Creatures do not flee: that stays the original's.

**A rider's two blows (ours).** Records 5..9 and 10..14 of a rider's archive are both weapon strikes; the script that would say when each is used (ASCR0145) is not in MONSTER.BSA. A rider turned has the second in the pose a caster casts with (`arm_set`), and each blow draws one or the other (`dungeon_set_second_swing`, `swing_pose` in `combat/motor.c`). It has no hurt pose and no idle.

