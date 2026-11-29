# Sprites

Flats: the camera-facing pictures of torches, candles, furniture, plants, people and animals. Read this before editing how `worldpics.c` places and paints flats, `wld_make_sheet`, `draw_flat` in `drawflat.c`, or the frame code in `texture.c`.

## Upright

A flat faces the camera's yaw and stands upright whatever the pitch, as Daggerfall's flats and Daggerfall Unity's billboards do. Its card is a vertical wall through where it stands, square to the camera's horizontal forward. So its bottom edge is on the floor it stands on, and its depth on the card is where it is: a flat by a wall is drawn in front of the wall, and its feet stay on the floor's line on the glass, at any pitch.

Every flat of a frame faces the same way, so `draw_frame` works the facing out once (`dr_flats_face` in `drawflat.c`, `flat_view_up` in `gfx/flatview.h`: world up turned to the view; the right axis is the view's own x). A flat is its centre turned to the view once, plus and minus half its width along x and half its height along that axis (`flat_view_corners`). Each flat used to take a sine and a cosine for the facing and turn four world corners. The header is where `draw_flat`'s numbers come from, so hostcheck works out the same ones (`check_flat_anchor`).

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

## Flicker

The light a flame casts wavers: see `docs/lighting.md`. Which lights flicker comes from these pictures, not the light records.

## Sight

`Flat.sight`, in 16s of world units: a flat farther than that across the ground from the camera is not drawn (`scene_visible_sprites`). 0, every place's own flats, draws at any distance. A streamed world's flora uses it (3072, `docs/streaming.md`, Flora): there are too many trees to draw out to the far clip.

## Held

`Flat.held` 1 draws `Flat.frame` of the sheet (modulo its frames), whatever the clock: an entity's held frame (`Entity.hold`, `docs/entities.md`), a swing the game plays once. 0, as every flat a block builds has it, runs the cycle at its rate.

## Mirrored

`Flat.flip` 1 draws the flat left to right reversed (`draw_flat` swaps its texels' left and right). An entity's view that faces the viewer's right is its left one mirrored (`docs/entities.md`). 0 for every place's own flats.
