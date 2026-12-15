# Sprites

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

Flats: the camera-facing pictures of torches, candles, furniture, plants, people and animals. Read this before editing how `worldpics.c` places and paints flats, `wld_make_sheet`, `draw_flat` in `drawflat.c`, or the frame code in `texture.c`.

## Upright

A flat faces the camera's yaw and stands upright whatever the pitch, as Daggerfall's flats and Daggerfall Unity's billboards do. Its card is a vertical wall through where it stands, square to the camera's horizontal forward. So its bottom edge is on the floor it stands on, and its depth on the card is where it is: a flat by a wall is drawn in front of the wall, and its feet stay on the floor's line on the glass, at any pitch.

Every flat of a frame faces the same way, so `draw_frame` works the facing out once (`dr_flats_face` in `drawflat.c`, `flat_view_axes` in `gfx/flatview.h`: world up turned to the view, and the right axis, the view's own x). A flat is its centre turned to the view once, plus and minus half its width along right and half its height along up (`flat_view_corners`). With the view rolled (`camera_roll`, `docs/glide.md`, The view's roll) both axes turn with it, right becoming (cos, sin) in the view, so the card stays upright in the world and only its picture turns on the glass. Each flat used to take a sine and a cosine for the facing and turn four world corners. The header is where `draw_flat`'s numbers come from, so hostcheck works out the same ones (`check_flat_anchor`).

Seen from steeply above, an upright card thins toward a line, as it does in Daggerfall.

### The lean (`flatlean`, off)

Up to 2026-11-24 a flat leaned with the view instead: looking up or down tilted its up axis with the camera's (`flat_facing`), up to 50 degrees (`FLAT_LEAN_MAX`), so a steep look still showed the picture square. It tilted about the centre. Looking down, the top went away from the camera, into the wall behind, and the bottom rose off the floor toward the camera: sprites cut into walls and floated (reported in play). Pivoting at the feet instead would have kept them on the floor, but sent the top further into the wall. So the lean is off, and the console's `flatlean 1` (`scene_set_flat_lean`) brings it back as it was, for those who prefer the picture square. While it is on, the cull box is widened by `h/2 * sin(FLAT_LEAN_MAX)` so the leaned top is not dropped (`docs/culling.md`); off, the box is the upright card's.

The near plane cuts a card as it cuts any polygon (`dr_emit_poly`, `clip_view` in `drawmodel.c`).

## Where a flat stands

A flat is drawn as a quad round its centre (`draw_flat`). The file gives one point for it, and that point is not the same in a dungeon and a town:

- **RDB (dungeons): the centre.** Daggerfall Unity places dungeon flats at their point as it is (`RDBLayout.AddFlat`).
- **RMB (towns): the base.** Daggerfall Unity lifts town flats by half their height (`AlignBillboardToBase` in `RMBLayout`), and `paint` does the same, outdoors only.

The data agrees. Of the hold's flats over a floor, 58 have their point at mid-height and 1 at the base; the castle's flats over a floor have it at mid-height (an 87-tall one 43 up). Daggerfall city's have it at the base, 436 of 447 (4 units up: the props' own -4). The rest hang on walls or stand on tables.

`paint` used to lift every flat by half its height, so every dungeon sprite floated half its height in the air: the castle's king and queen beside their thrones, every torch above its bracket. hostcheck now checks that a third of the hold's flats over a floor, and most of a farm's, stand with their bottom on it (`flats_on_floor`).

## Animation

Daggerfall's animated flats are TEXTURE records of several frames (`texture_frame_count`, `texture_load_frame`): flames, waterfalls, townsfolk, animals. In `TEXTURE.210`, the light flats, records 0–6, 16–21 and 24–26 are flames of 4 or 5 frames; the lanterns, chandeliers and lamp posts are one. The record's frames are either row-RLE, each frame more entries in the row table, or a table of one offset per frame, each to a frame of its own size; the loader reads both.

A record's frames go into one **sheet** (`wld_make_sheet` in `worldpics.c`): side by side, 2 texels apart, in the smallest power-of-two square whose grid holds them all. A narrow flame's frames fit the square its first frame was padded into anyway: the hold's torch, 16 × 94, has its four frames in the same 128 square. The picture says where they are (`Image.frames`, `frame_cols`, `frame_dx`, `frame_dy`; `width` and `height` are one frame's), and the engine shows frame k by moving the texture coordinates to its cell. Nothing is uploaded or bound per frame. The later frames, once laid in, and the first frame's own square are given back to the place's heap (`docs/memory.md`, What a place gives back).

**Frames too large for a 256 sheet** are taken at half their texels, or a quarter (`texture_sheet`), with the picture's scale changed so its size in the world stays. The card takes 256 at most, and such a record used to go still without a word: four frames of a Giant Bat's front (217 × 167), an Imp's front and a Grizzly Bear's sides showed one frame while its other views walked. A shrunk sheet is point sampled, every second texel, since palette indices cannot be averaged: softer up close, but it moves. It takes the same card bytes as the still 256 square it replaces.

A slot per frame was tried first. Each frame is padded into its own square, so it cost the hold 36 more pictures and 440 KB, and on a 2 MB card the budget would have paid for the torches with blurrier walls. The sheets cost 190 KB, the few wide flames whose frames need the next square up.

The game says how fast (`Flat.rate`): flames 12 frames a second, everything else 5, as Daggerfall Unity runs them. Each flat starts at its own frame (`Flat.phase`, from where it stands), so the candles in a room do not move in step. The frame comes from real seconds (`dr_anim_time` in `drawflat.c`), so a flame moves with the world clock stopped. A record whose frames do not all load, or do not fit a 256 square, stays still.

The sheet's mip levels bring the frames' cells within a texel of each other two levels down, so a flame far off may take a trace of the next frame at its edge.

## Walls that move

A model's face can wear an animated record too. In all of ARCH3D four records on seven models do: `TEXTURE.087` record 0, the forge and fireplace fire (4 frames of 64 × 40, models 41116 and 41117), `TEXTURE.086` record 4 (6 frames of 16 × 16, model 74039), and `TEXTURE.356` records 0 and 2 (4 frames, 64 × 128 and 64 × 64, models 74144 to 74147). Until 2026-11-29 such a face was drawn on frame 0: a smith's forge with a still fire (VM report, traced by GAME).

A wall cannot be a sheet: its picture repeats across the face, and a sheet cell's texture coordinates would run on into the next frame. So each frame is its own picture, tiled as any wall, in its own slot. Frame 0 is the picture the faces name, and it says where the others are (`Image.wall_frames`; frame k in slot `wall_first + k - 1`; `wall_ms`).
- A place loaded whole (`wall_frames` in `worldpics.c`): the frames go in the slots right after frame 0's as it is placed. Daggerfall's smithy (block 9, record 4) has the forge's.
- A streamed world (`wres.c`): a record's frame count is known only once its file is read. So at frame 0's first read (`decode_pic`, its file already in RAM: nothing more is read) the registry gives each other frame a slot of its own, in no hash. They are held and released with frame 0 (`wres_hold`, `wres_release`), and `wres_load` reads them after it, a part a call, under the same budget. A trim may free them apart from it; frame 0 read again finds their slots and reads them back.
- The draw (`wall_frame` in `drawmodel.c`): where a face's picture is looked up (`emit_cached`, `draw_tris`, `draw_face`), a picture with frames gives the slot of the one showing; a frame not in RAM yet shows frame 0. Every other face pays one field's test. Each frame is noted for the card's residency with its model (`note_slot`), so they sharpen together.

**How fast: the record's own time.** FALL.EXE takes an animated record's frame as its animation clock over the record's frame time, the u16 at +0x16 of its header, wrapped by the frame count (`xn_tex_cache_lookup`, frame −1 for a model's face and the terrain). The clock counts milliseconds (DOCUMENTER: a 140 Hz interrupt of 1828/256 ms, added up once a frame by `frame_ticks_update`), so the time is a frame's milliseconds (`texture_frame_ms`): 85 for the forge fire (11.8 frames a second), 142 for `TEXTURE.086`'s (7), 242 for `TEXTURE.356`'s (4.1).
- Ours runs on real seconds (`dr_anim_time`), as the flats do, and all of a picture's faces turn together.
- Two of FALL.EXE's ways are not kept: its clock gains at most 100 ms a frame, so below 10 frames a second every animation slows with the game; and it wraps only the quotient's low word (Q-TEX-07), which skips the wrap past 65,536 frames (77 minutes of play at 71 ms).
- The flats keep Daggerfall Unity's 12 and 5 (Animation, above). By the records' own times flames would turn at 14 (71 ms) and the animals at 4.7 (214).

**What it costs.** Seven models in all ARCH3D. The forge fire's three more frames are three more 64 × 64 squares on the card, about 11 KB each with their mip chains, counted in the place's budget as any picture is.

## Flicker

The light a flame casts wavers: see `docs/lighting.md`. Which lights flicker comes from these pictures, not the light records.

## Sight

`Flat.sight`, in 16s of world units: a flat farther than that across the ground from the camera is not drawn (`scene_visible_sprites`). 0, every place's own flats, draws at any distance. A streamed world's flora uses it (3072, `docs/streaming.md`, Flora): there are too many trees to draw out to the far clip.

## Held

`Flat.held` 1 draws `Flat.frame` of the sheet (modulo its frames), whatever the clock: an entity's held frame (`Entity.hold`, `docs/entities.md`), a swing the game plays once. 0, as every flat a block builds has it, runs the cycle at its rate.

## Mirrored

`Flat.flip` 1 draws the flat left to right reversed (`draw_flat` swaps its texels' left and right). An entity's view that faces the viewer's right is its left one mirrored (`docs/entities.md`). 0 for every place's own flats.

## Blob shadows (2026-12-03, ours)

A soft dark disc on the floor under each of the nearest people and creatures, so a sprite stands on the floor instead of sliding over it (`docs/game-additions.md` 4). `draw_entity_shadows` (`drawflat.c`), in the sprites' stage after the scene's own flats and before the entities, so each stands over its own:

- **Which.** Within `SHADOW_REACH` (1024) of the camera, the nearest `DRAW_SHADOWS_MOST` (12) living entities whose feet are in the view; not a dead one (a corpse lies on the floor), a hidden one, a see-through one (a ghost) or a glowing one.
- **Where.** A square `SHADOW_SPAN` (2.4) times the entity's radius across, at least `SHADOW_SIZE_LEAST` (16), on the floor under its feet (`collide_floor_at`, from `SHADOW_FLOOR_ABOVE` over them to `SHADOW_DROP_MOST` (256) below), lifted `SHADOW_LIFT` (0.75) off it so it does not fight the floor's depth. The floor is asked again every `SHADOW_FLOOR_SECONDS` (0.25) of real time, or when the entity has moved `SHADOW_FLOOR_MOVE` (24), held in a cache of the twelve: each query a thin column. A new entity takes an empty slot, else the one asked for longest ago (`ShadowFloor.seen`, by `draw_entity_shadows`' frame), so a slot of one drawn in the same frame is never taken (2026-12-04). The floor is sampled at the feet and a disc's radius either way along x and along z, and the disc is tilted to the plane those give, each corner at the plane's height, so it lies on a ramp or a hillside instead of cutting into it (`shadow_rise`, `gfx/shadowplane.h`, host-tested). Each axis's two halves are taken apart: a half counts when its sample found a floor and rises no more than `SHADOW_SLOPE_MOST` (0.7 a unit, about 35 degrees) from the feet; both count, the disc takes their mean; one, that one alone (beside a wall, whose side has no floor within `SHADOW_FLOOR_ABOVE`; at a ledge, whose side drops away); neither, it lies level at the feet (a stair's middle, both halves over a riser). So there is a disc wherever the feet have a floor: what reaches into a wall or under the next step is hidden by the depth test, and what overhangs a drop floats a step at most. Before (2026-12-04, measured over Privateer's Hold by BUGFIXER), a side without a floor or a plane past `SHADOW_SLOPE_MOST` left the disc out, and it came and went along walls and on stairs. Five floor queries a refresh, at most some 240 a second for the twelve; a slot newly given starts part way through its quarter second by its place in the cache, so twelve entities seen in one frame refresh across twelve frames, not all in one (ENGINE's note, 2026-12-03). The disc's handle and the floors' cache are forgotten whenever the card is reset (`draw_prepare`), as the water's ripple handle is, so a handle of another place's is never bound. An entity high over its floor (a bat, a creature on a ledge) casts a smaller and fainter disc, none at `SHADOW_DROP_MOST`. None on a floor under water (`scene_water_at` over the floor): the surface is drawn over it.
- **The picture.** `DRAW_SHADOW_TEX` (16) a side, made by code (`draw_shadow_picture`, `drawpics.c`): white, darkened toward its middle by `DRAW_SHADOW_DEPTH` (0.45) as `1 - depth (1 - r²)²`, uploaded with the light falloff (512 bytes).
- **The card.** `glide_shadow`: the frame multiplied by the picture (`GR_BLEND_DST_COLOR, GR_BLEND_ZERO`), clamped addressing, depth tested and not written, no fog. Glide fogs a polygon's colour before the blend, so a fogged disc would multiply by the fog's colour, not darken; instead each disc is faded toward white by what the fog takes at its distance (the frame's fog, `draw_view`, linear from its start to where it is solid in the disc centre's view depth, as the card's fog table runs) and by its height, none where the fog is solid: `glide_shadow_strength`, the texel times k plus 1 - k (`GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL` by the constant's alpha k, its grey 1 - k), one register a quad. Multiplying darkens in proportion to the light already there, so a dark room shows little shadow and a sunlit street a clear one, with no work of the light's. Twelve small quads, each a read of the frame a pixel over a few hundred pixels.
- **The switch.** `shadows` in the console (on by default). `draw_shadow_count` is how many were drawn last frame.
