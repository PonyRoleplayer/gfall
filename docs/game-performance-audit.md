# The game layer on the 233: what eats time and memory (2026-11-28)

An audit of `src/game/dagger/play/` and `apps/gfall/` for the Pentium MMX 233 with 64 MB, made by reading the frame's path and timing the suspects on the host. The engine and `places/` were tuned earlier with the profile (`docs/profile.md`, `docs/pentium-mmx-performance-audit.md`); this is the game's own share, the `play` stage of `prof`.

Host timings are a modern machine's. The 233 is taken as 50 to 100 times slower for code that walks memory. Nothing here was measured on the target: the `prof` panel's `play` stage on the VM is the judge (checklist rows 132 and 133).

## The frame's path

`apps/gfall/main.c` each frame: `play_frame` (rules, the body, combat, magic, the quests), `seam_world_step` (the stream, the street, the building), `seam_creatures` (piles, creature pictures), then `gfx_frame`, which calls back `seam_present` and `play_draw` for the HUD and the pages. A page that is up (inventory, talk, a message) replaces the world's part of `play_frame`.

## Found and fixed

| What | Where | Before | Now |
|---|---|---|---|
| Finding an object by its id walked every row | `objects.c` `object_store_find`, behind `object_at` and `object_edit`, called everywhere | 78 ns a hit and 1,445 ns a miss with 1,600 objects (host); the table was 256 rows until 2026-11-28, now it grows | a hash index in the store: 3 ns either way |
| The pack's weight for the walk's speed | `play_frame`, every eighth frame | every item walked, and for each its owners by more walks: 974 µs with 1,600 objects (host), a hitch of tens of ms on the 233 eight times a second | 18 µs a sum, and summed only when an object or the purse changed (`inventory_pack_weight`, `object_serial`) |
| The piles on the ground outdoors | `ground_frame`, every frame | every object walked, and every object again for each pile in range | chosen again only on a change, a move of 32 units, or a sprite the engine took back |
| A place's treasure, corpses and dropped piles | `hold_dropped_piles` (`apps/gfall/world/piles.c`), at every game event (a kill, a hurt, a minute) | two walks of the objects for each treasure and corpse | the place's containers gathered in two walks, then asked |
| The save's snapshot | `main.c`, at every pause | `gfx_thumbnail` reads the frame back from the card: 50 to 70 ms in the VM's log at every message box, page and map | taken when the options open, the only way to the Save screen |
| A creature's sight ray | `foe_step`, every frame for each creature awake | a triangle gather every 384 units of the ray, up to six a creature a frame | 20 times a second (`FOE_SIGHT_PERIOD`, the original's think), the answer kept between |
| The arrows carried | `arrow_count`, every frame a bow is ready | a walk of the objects | kept until an object changes |
| Creature action sheets | `hold_creature_art`, at a place's door | every kind's attack, hurt, cast, shoot and corpse sheets read at once: Castle Daggerfall 40.1 MB of place heap, the hold 29.8 | read as a creature of the kind comes near (`hold_action_art_step`, `docs/entities.md`); with ENGINE's give-backs (a sheet's frames, a sprite's raw pixels) and a 2 MB cap on the TEXTURE files kept (`HOLD_TEXTURE_FILE_BYTES`): 11.8 and 9.5 MB at the door |
| A creature's keep row | `store_health` (`combat/dungeon.c`), at a creature's build and at every step of its motor | a keep row written for every creature of a place, and a binary search of the keep a creature a step: 76 rows for a small dungeon entered and left untouched, all of them in every save until the sweep | none for a creature still as its marker made it (`foe_untouched`), and no search: the same dungeon leaves 0 rows (2026-11-29) |
| The first seconds of a place | `main.c` `enter_place`, then play | the quests' first run (a new game's first quest read from its files) and the creature pictures near the door were left to the first frames of play: hitching after the first message is closed (VM report) | done under the loading screen (`seam_prime`): the quests run once, every creature within 2048 units stands with its walk and idle sheets, those within 1024 have their action sheets; while a page or a message is up the reading goes on (`seam_idle_load`) |
| A faction found by its id | `faction_index` (`play/people/standing.c`), from the talk, the quests, the politics, the street (58 callers) | a walk of the 366 factions each time | an id-to-index table (1024 ids, FACTION.TXT's run 1..977) made with the table; past it the walk |
| A region's ruler, coven and temple | `politics_ruler`, `politics_coven`, `politics_temple`, `politics_underworld` (`politics.c`), and the prices' and the rumours' own walks for a ruler | a walk of the factions each time: the region events' month's roll 0.19 ms on the host, some 10 to 20 ms in one frame on the 233, once a game month | worked out once from the table (`regions_know`): the roll 0.016 ms |
| The street's talk's sight rays (2026-11-30) | `gfall_overheard_step`, a ray each talk 4 times a second, two more a talk while the watch hunts | 0.04 ms a ray on the host, 2 to 4 ms on the 233, cast for speakers too far or behind the view to be read, several in one frame | no ray for a line that could not be drawn (past `READ_FAR` or behind the camera), and at most `OVERHEARD_CASTS_MOST` (2) a frame across every talk, a check that finds none waiting a frame |
| The talk's lines wrapped for the screen | `gfall_overheard_draw`, every frame | each page measured a character at a time, twice a frame, for every talk shown | wrapped once a page and a view's width, the rows and their widths kept (`page_rows`) |
| The region events' props: the square | `square_cell` (`places/props.c`), a town's middle block, in one chunk step | 49 cells counted round each of 4,096: 0.11 ms on the host, some 6 ms in one step on the 233 | a summed table of the walkable cells, a window in four reads: 0.05 ms; the placer held statically (its table is 17 KB, past a stack probe) |

### A second pass (2026-12-01): the frame measured, its spikes traced

Made with a benchmark of the app's own frame path on the host (`play_frame`, `seam_world_step`, `seam_creatures`, `seam_present`, `play_draw`, 30,000 frames each standing and walking in Privateer's Hold and in Daggerfall's streets, the entities' near-gather made each frame as `draw_frame` makes it), and a trace of the one frame a spike fell in (every function's time in that frame, by the compiler's entry and exit hooks). Both are in `tools/gfall-bench/` (`sh tools/gfall-bench/build`, then `./build/gfall-bench`; not built by make): the benchmark is the game's host suite with its calls put into a copy of `tests/check_world.c` where the game stands in the hold and in Daggerfall, so it needs no setup of its own, and the run is the same every time, so a spike's frame number names the frame to trace (`BENCH_TRACE="hold, standing:120" ./build/gfall-bench-trace | sh tools/gfall-bench/build names`). Run it before and after a change to the frame. Host microseconds; the 233 is taken as 50 to 100 times.

What it found first is that the steady cost is small: 10 µs a frame in the hold and 3 to 12 in town, half a millisecond to a millisecond of the 233, one or two in a hundred of a frame at 20 a second. What was worth fixing were the frames that stood out, and two per-frame costs:

| What | Where | Before | Now |
|---|---|---|---|
| A walking encounter's pictures | `encounter_minute` to `outdoor_spawn` to `hold_streamed_foe_art`, the minute an encounter is rolled in the street at night | the kind's 30 pictures read and made in that frame: 0.9 ms, 45 to 90 ms of the 233 and the disk's wait | read a part a frame (`art_parts`, `encounter_coming`), the creature let in when they are in memory, some 25 to 50 frames after its roll; a rest's encounter is still made at once. No frame over 0.06 ms |
| A climber's wall, and every `interact_cast` in a streamed town | the engine's `first_wall`, asked each frame by `climb_update`, and by a missile's flight, a blow, the street's sight, the use key | every model slot asked, 23,000 in a town: 40 µs a frame while climbing | the spans the ray enters, then their models (`docs/culling.md`, Rays): a couple of µs |
| A creature's sight line | `dg_visible`, every creature awake 20 times a second | a triangle gather every 384 units and a ray through it: 0.47 µs a line in the hold, 0.63 in a town | the engine's line test with its quick rejects: 0.45 and 0.12, the same answers, and no gather's limit for a long line to lose walls past. The hold's `play_frame` 7.1 µs to 4.3 standing, 8.4 to 5.2 walking |
| The moons' pictures | `moonsky_frame`, the first frame of night | two files read and decoded in that frame, in a dungeon too: 0.18 ms | read under the loading screen of a place with a sky (`moonsky_place`); none in a place without. The moons' directions kept for the game minute |
| A politics round | `politics_round`, every `POLITICS_PERIOD` and twelve times under a new game's loading screen | `max_child_power` asked every faction whether it was under each party, a walk up the tree each, 55,000 a round: 0.46 ms a round, 5.5 ms for a new game's twelve (0.3 to 0.5 s of the 233) | each faction's descendants listed once (`under_know`), and the region's coven taken from `regions_know`: 0.049 ms a round, 0.59 ms the twelve. The same powers and the same random draws after 60 rounds |

Measured and left: the quest machine is 0.01 µs an op (0.15 µs a frame with one quest of 15 ops), so the 32 quests of 100 ops it has room for would be 32 µs, and a handful is nothing: item 2 below needs no change at 20 frames a second. A town's street is the largest steady part (`people_update`, 8 µs a frame with 90 walkers: each asks the near-gather whether its step is free); it is one percent of a frame on the 233 and was left.

### A third pass (2026-12-04): the fight, the pages, the rays, the stream's meshes

`tools/gfall-bench` grew what the frames of standing and walking do not show: a fight (every creature of the hold woken knowing where the player is, as a blow on a sleeper does, `monster_wake_all`), the pages up with the hand moving over them, the three rays a game asks of the place, and game time passed in bulk (an hour, a day, a week). The steady frames were as before (8 µs in the hold, 6 to 13 in the streets); these were not:

| What | Where | Before | Now |
|---|---|---|---|
| A fight's first seconds | `foe_step`'s sight, every awake creature | each looked every think of the original, 20 a second, which at our 20 frames is every frame; woken together, all 29 within reach looked in the same frame: 0.86 ms in one frame on the host | one farther than `FOE_SIGHT_NEAR` (768) from its target looks `FOE_SIGHT_FAR_HZ` (4) times a second, in the frame a shared clock passes its slot, so the creatures share the frames out; near ones, those that swing, as before. The fight's worst frame 0.07 to 0.10 ms |
| The rays that want only the wall | a climber's wall (every frame of a climb), a ceiling's probe, a missile's and an arrow's flight (every frame), a blow on a wall | the use key's cast, which walks a streamed town's 15,000 usable slots and every entity after the wall: 10.2 µs a ray in Daggerfall | `interact_wall` (ENGINE's, `docs/interact.md`): 0.6 µs |
| Whether anyone sees | the street's witnesses at a crime (every person in the street), the watch's, an area spell's, a quest's creature put out of sight | the same cast, its wall's distance compared: some 90 casts at a crime, 0.9 ms on the host | the line test (`scene_line_blocked`): 0.3 µs a line. The arrows' gather every 384 units and their second cast for the model struck are one wall ray |
| The town map under the hand | `townmap_compose`, at every building the hand crossed (the line naming it changes) | the whole map composed again: 26,000 cells through `map_at` and `townmap_colour`, 0.16 ms on the host | the map under the line kept (`g_base`, made again when the view, the zoom, the mode or the marked name moves), the line drawn on a copy: 0.04 ms, which is the three copies of the screen |
| A bat's step | `body_fly_step`, every frame for every flyer | `collide_overlap` twice a step | once, when its feet are where the last step left them clear (ENGINE's, `docs/collision.md`, Free flight) |
| A streamed mesh's parse | `arch3d_load`'s slit pass (`slit_find`), a building's first sight in a session, in one stream step | each face walked every face that began left of its end: a third of every load, the town's 349-face houses 1.24 ms on the host | a grid of the model's faces (`docs/culling.md`, Slits): 0.84 ms, the same corners to the bit; weld is the largest part left |

Measured and left: the pages are cheap with the hand moving (0.2 to 0.4 µs a frame: they repaint only on a change); time passed in bulk is 0.22 ms a day on the host (`magic_minutes` and its ailments walk every effect a minute), some 70 to 150 ms for a week's journey on the 233, which the travel screen covers; a mesh's parse is still a hitch of a stream step (some 40 to 80 ms of the 233 for a large building, once a session), and only a parse cut across steps would take it away.

Bugs met on the way and fixed: a climb dropped under every eave narrower than the body, and a fast clock threw a climber off (`docs/fixed-bugs.md`); creatures past the 128th of a place stood inert (`FOES` is 192; 42 dungeons have more than 128, the most 180); entering a castle ended the game with "texture count" (ENGINE: the texture cache holds 1024 pictures); a screen mode left on the stack would stop the clock for good (`state_mode_settle` clears it and logs it).

## Left, in the order I would take them

1. ~~Pages read their art from disk at every repaint.~~ Done 2026-11-28: a page's IMG, CIF and TEXTURE pictures are read once while the page is up (`page_img`, `page_cif`, `page_file`, `page_texture_frame` in `apps/gfall/screen/pageart.c`; dropped when another page takes the screen), the paper doll is kept until what it shows changes (`paint_doll`'s key), and an opaque picture goes onto the canvas a row at a time. A repaint on the host: the inventory 168 to 66 µs, the sheet 151 to 62; the painting itself 90 to under 20 µs. The engine's `pic_update` was the rest of a repaint (44 µs on the host for a 320 x 200 picture, changed or not): since bbf3cf8 it compares a tile's rows with the canvas before it cuts, 4.2 µs for an unchanged page and 12 µs with one tile changed.
2. **The quest machine runs every op of every active quest every frame** (measured 2026-12-01: 0.01 µs an op on the host, nothing to do at a handful of quests; see the second pass above) (`quest_run` from `state_frame`, as FALL.EXE's `quests_run_all`). Up to 32 quests of some 20 to 100 ops: a dispatch and a gate each. With lookups by id cheap now this is thousands of small steps a frame, unmeasured on the target. If `prof` shows it, run it at the original's pace (some 20 times a second) and keep the per-minute pass as it is.
3. **Encounter kinds no placed creature shares are read whole at the door** (`prepare_encounter_art`: 31 pictures a kind, up to `ENCOUNTER_ART` 20 kinds). The same on-demand reading as the action sheets would take them, with the walk sheets read before a spawn is let in.
4. **The item maker's rows and a worn item's enchantments** are looked up each frame for every equipped slot (`enchant_frame` through `item_enchantment`). Cheap now that an object is found at once; `itemmaker_row` still walks its own table.
5. ~~`moonsky_frame` works two moons' directions out with trigonometry every frame of the night.~~ Done 2026-12-01: kept for the game minute.
6. ~~The window glass drawn by day as well as by night.~~ Done by ENGINE (da0190d): by day the glass is the level palette's own entry and costs no pass; the added pass runs after dark only (`docs/daylight.md`, Windows).

Memory at a place's door, place heap on the host (about 10 MB more is kept outside the place, and up to 2 MB of TEXTURE files in the cache's own heap): Castle Daggerfall 40.1 MB before, 11.8 now; Wayrest's palace 32.6, 11.0; Sentinel's 33.9, 10.9; Privateer's Hold 29.8, 9.5; the dungeon with the most creatures (region 1, index 223) 45.6, 8.9. The heap grows with the kinds met and falls only when the place closes.

The start of a new game, after the first message: the quests' first run and the creature pictures near the door are under the loading screen now. ENGINE checked the place's song: it is chosen and parsed under the loading screen too (`draw_prime`), and nothing of it is left to the first frame of play. If a hitch is still felt there on the VM, ENGINE has offered a recorder of the session's worst frames by stage in `prof log`, which would name it.

## Sizes: the files to split

The rule of thumb here is that a C file should be readable in one sitting. All seven that were past it were split on 2026-11-29, each a move with no change of behaviour, the statics a file's parts shared put in a header of the family's own, and each new file's includes cut to what it uses:

| File | Was | Now |
|---|---|---|
| `apps/gfall/world/world.c` | 77 KB | `world.c` 22 (open, land, step, close), `art.c` 23 (creature pictures), `piles.c` 24 (treasures, corpses, dropped piles), `arrows.c` 4, `summon.c` 4, `transport.c` 4; `internal.h` |
| `play/combat/dungeon.c` | 66 KB | `dungeon.c` 26 (the table of creatures and its calls), `blows.c` 21 (what hits a creature, the player's blows and arrows), `motor.c` 20 (the creatures' step); `dungeon_internal.h` |
| `apps/gfall/screen/possessions.c` | 71 KB | `possessions.c` 12 (the presenter), `pageart.c` 9, `doll.c` 13, `packpages.c` 12, `makerpages.c` 10, `talkpages.c` 6, `bookpages.c` 6, `hudmarks.c` 5; `pages.h` |
| `apps/gfall/screen/screen.c` | 57 KB | `screen.c` 18 (canvas and presenter), `screenart.c` 18 (the art read), `chargenpages.c` 13, `panels.c` 9; `screenparts.h` |

The two of `places/` followed the same day, with ENGINE's leave (nothing of its was in flight there):

| File | Was | Now |
|---|---|---|
| `places/world.c` | 77 KB | `world.c` 23 (assemble, keep, the accessors), `worldfoes.c` 15, `worldlights.c` 13, `worldpics.c` 11, `worldblocks.c` 11; `world_internal.h` |
| `places/wild.c` | 58 KB | `wild.c` 17 (the session and the chunk's steps), `wildtown.c` 15, `wildland.c` 14, `wildflora.c` 8; `wild_internal.h` |

And the last, the same day: `tables/classic.c` (76 KB of data cooked from FALL.EXE) is `classic.c` 5 (the weather's odds, the calendar), `classic_town.c` 17, `classic_items.c` 16, `classic_enemies.c` 14, `classic_quests.c` 13, `classic_magic.c` 11 and `classic_careers.c` 4, each table with its accessor; they share nothing but `classic.h`. No file of the game layer is over 48 KB now (`places/dunstream.c` and `formats/arch3d.c` are the largest).

The engine's five largest files followed, split by ENGINE the same day: `docs/architecture.md`, `src/engine/`.

`tools/` has no script for this; the method was a script cutting the old file by line ranges (or, for `places/`, by its functions, each with the comments and numbers before it), a rename of what became shared, and a pass that drops each `#include` a file compiles without under both the host's and the target's flags.

## Numbers named in this pass

The clock's PIT constants and the 90 ticks of a game minute (`state.h`); the pile's archive, size and key bit, the corpse's usable and the treasure kinds (`apps/gfall/world/piles.c`, `ground.h`); the creature picture radius and budget; `ENEMIES_NEAR` used where 1024 stood in `play_frame`. The quest layer's literals are still as `docs/magic-numbers-gap.md` lists them.

## How to check on the VM

`prof` and `prof log` (docs/profile.md) in: the hold after a fight with corpses about; a town street by day and by night; Castle Daggerfall's throne room and a corridor; with the inventory open while moving the pointer over the lists. The `play` stage is the game's. A frame that takes much longer than its neighbours every so often is the pattern the fixed items made; say where it still shows.
