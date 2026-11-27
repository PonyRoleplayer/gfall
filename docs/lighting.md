# Lighting

Dungeons are lit by the place's own lights. Outdoors, the same decals are the street lamps, lit only at night, and the sun and the moon light the rest: `docs/daylight.md`. Read this before editing `src/engine/scene/light.c`, the light pass in `draw.c`, `glide_tint` or `glide_decal` in `glide.c`, or the light records in `rdb.c`.

## Where the lights come from

An RDB block lists its objects by type: 1 is a model, 3 a flat, and 2 a light. `rdb.c` used to skip type 2. Its resource is 10 bytes:

| Offset | Size | Use |
|---|---|---|
| 0 | 4 | Unknown. Small numbers in most records: 41 distinct values, 3 to 68, about 19 on average. Not kept. |
| 4 | 4 | Unknown. 0 or -2. Not kept. |
| 8 | 2 | Radius, in world units. Daggerfall Unity reads it the same way. |

The position is the object header's, like a model's or a flat's: y is negated into the engine's y-up.

What the data says, from all of `BLOCKS.BSA`:

- 187 dungeon blocks, every one with lights: 4268 in all. Privateer's Hold has 71; Daggerfall's castle 278.
- Radius: 1291 under 64, 2803 from 64 to 127, 174 above. 80 is typical.
- 93% of lights sit within 64 units of a flat from `TEXTURE.210`, the torch, candle, or brazier that shows them. The two are separate objects; the light usually sits 3 to 30 units from its flat.
- The rest, 312, light a room on their own, with no flat near them.
- The first field does not follow the flat's picture: it averages 17 to 27 for every torch and candle kind. It may be a brightness, but nothing here uses it yet.
- RMB blocks, the outdoors, have no light objects. `world.c` makes one for each `TEXTURE.210` flat there instead (`docs/daylight.md`).

Flats from `TEXTURE.210` are marked `Flat.glow` by `rdb.c` and `rmb.c`, and drawn full bright.

A model that moves (a door, a lever, a lift: `Scene.movers`, `docs/interact.md`) gets no decals, since they are cut where it stood and would stay there when it swings. It is drawn in one colour instead, the ambient raised by the lights round its box as the place built it, the sum a sprite gets (`light_model_rgb`).

### A building's inside

A house's inside has no light records. Each `TEXTURE.210` flat there is a light, always lit, and since 2026-11-25 each is the light its file gives (`world.c`, `add_lamps`, `inside_lamp`). Before, every one reached 480 units at full strength, and a hall of four lamps was one even wash with no lamp seen as a source.
- **Its file's light.** FALL.EXE lights a building's inside this way (decomp `func_000830C7`, case 43, a building's inside; `xn_light_add` in `src/engine/xlight.h`). The flat's faction field, the i16 at 14 of its 17 bytes (`FLAT_FACTION` in `rmb.c`, kept as `Flat.lamp`), is its light: the low byte its intensity, 0 for none, at most 32 (`LAMP_INTENSITY_FULL`); the high byte its radius in world units.
  - Its reach is that radius: `Light.radius` is it over `LIGHT_RANGE_DEFAULT`, so at the default range of 3 the light ends where the file says.
  - Its strength is intensity / 14, at most 1, folded into its colour (`Light.rgb`; `LAMP_INTENSITY_SHOWN` in `world.c`).
  - Daggerfall city's 647 insides have 1,722 light flats, most with a radius of 80 to 180 (119 on average) and an intensity of 8 to 20 (13.9). So the typical lamp is drawn at full strength, as a dungeon's torch is and as every lamp was before; a dimmer one less (8: 57%), a brighter one at full too. A pool is one multiplied pass and can only double a wall, short of what FALL.EXE's strongest lights (32) do to its shading.
  - Strength as intensity / 32 (2026-11-25, the first cut) left every pool at a quarter to two thirds of that: on the VM all the insides' lamps looked dull and the turquoise lamp a murky grey (4c6a6f). That the original's intensity is linear in brightness is our reading, not measured against FALL.EXE.
- **No light in the file.** Three of those 1,722 have intensity 0: the Knights of the Dragon's turquoise lamp (record 8) in both their halls, and one brazier. FALL.EXE leaves them dark. Daggerfall Unity puts a white light at every `TEXTURE.210` flat inside a building, whatever its file says (`DaggerfallInterior.cs`, `AddLight`). We follow it, at the city's means (`LAMP_INTENSITY_DEFAULT` 14, `LAMP_RADIUS_DEFAULT` 120): every lamp gives light.
  - Records 7, 10 and 12 are exceptions: Daggerfall Unity's chandeliers with their candles out and its extinguished lamp. They give light only when their file says so.
- **Its colour.** A lamp's light is the colour its picture shows (`lamp_hue`): the mean of the brightest fifth of its drawn texels (`LAMP_HUE_SHARE`), under the place's palette, pushed away from its own grey: with brightness Y = (3R + 6G + B) / 10 (`LUMA_*`), each channel c becomes Y + (c − Y) × `LAMP_SATURATION` (1.8), clamped at 0; then it is scaled so its brightest channel is full.
  - The push is there because those brightest texels are glass and flame with their white highlights, so their mean is pale. Unpushed, the turquoise lamp was aef3ff, nearly white: on Daggerfall's warm walls its pool was a cool brightening, not a blue one, since a pool multiplies the wall and a brown wall has little blue to raise. Flames came out a little whiter than the dungeon's torch.
  - Pushed, the turquoise lamp is 7bebff, its green and blue nearly twice its red. The hall's brazier is 1, 0.86, 0.41 and its torch 1, 0.80, 0.20: the torch's orange (1, 0.8, 0.55) or deeper. The test holds blue and green at 1.8 times red or more for the turquoise lamp, blue under 0.65 of red for a flame.
- **Outdoors** a town's lamps are as before: radius 160, the torch's colour, lit by the hour (`docs/daylight.md`).

`lightview 512` in the console draws the lights within 512 units of the camera, the 64 nearest at most (`lightview` takes 0, which is off, to 2048): a square at each, and a ring as wide as its reach at its distance. Yellow when its decals passed this frame's cull, dim orange when not. It draws over walls, so a light behind one still shows. A light is drawn only when its centre is on the glass, and its ring only when at most 480 pixels wide. The first version drew every light up to the far clip: in LEVELFALL at 8192 the glass filled with rings, and a light beside the camera projected thousands of pixels off the glass, so its ring sent the card line coordinates past the SST-1's +/-2048. The card hung and took the machine with it. Anything drawn straight to the card has to stay inside that range; the scene's own polygons are clipped for the same reason (`docs/culling.md`).

## How it is drawn

Per-vertex (Gouraud) lighting does not fit. Daggerfall's walls are big quads, 256 to 512 units across, and a light reaches a few hundred, so most vertices sit outside every light. It would need the walls cut into many more triangles, and triangles are what the 233 pays most for.

So the light is laid on where it falls, as decals. It is the period's own trick: GLQuake drew its lightmaps on the Voodoo 1 the same way, a second pass that multiplies a light texture into the frame buffer. Here the light pictures are made at load from the place's light records, not baked by a level compiler.

1. The scene is drawn as texture times the ambient colour. The ambient is the RGB of Glide's constant colour (`glide_tint`), with the colour combine `SCALE_OTHER` by `FACTOR_LOCAL` of `LOCAL_CONSTANT`. A register, not a vertex colour: a triangle still carries no colour gradients. White keeps the old `FACTOR_ONE` path, so an unlit place draws exactly as before.
2. At load (`light_build`, from `gfx_prepare`), each light cuts its decals. For each face of each model whose box the light reaches, on the face's lit side: the light's height h over the face's plane, the circle it reaches on the plane, radius sqrt(R² - h²), the octagon round the part of that circle its picture has colour in (Black fill, below), and the face cut to that octagon. The cut is kept as a polygon in the world with texture coordinates across the square. A decal whose patch misses the circle entirely is dropped. A face of more than 32 corners, or not an exact fan, is cut triangle by triangle, unless it is flat and its triangles cover the whole of the square inside its outline: then that rectangle is one decal (`merge_face`). That is open ground outdoors (`docs/daylight.md`).
3. Each frame, after the models and before the sprites (`draw_lights`), every light whose decal box passes `scene_box_visible` (this frame's frustum and occlusion cells) draws its decals; a light that fails it costs nothing more, its flame and colour are worked out after. A decal's corners go from the world to the view through one matrix, the camera's rows with the pull toward the eye already in them, the camera taken off first. Each decal is tested on its own: the camera on its lit side, then its box against the frustum and cells. It is drawn 0.2% nearer the eye, so the same pixels pass the depth test on their own face.
4. The decal blend is `GR_BLEND_DST_COLOR, GR_BLEND_ONE`: the pixel becomes dst + dst × src. src is the falloff picture times the constant colour. Indoors that colour is the light's own (`light_tint`: `Light.rgb`, or a torch's when it gives none) times its flicker, one register a light as before. Outdoors it is the lamps' level times a flame colour, two layers deep in one pass (The lamps in one pass, below; `docs/daylight.md`). The decal's colour is the light it adds: black at its edge, so the edge leaves the wall exactly as it was, and at most white at its centre, which doubles the wall. Overlapping lights compound. A neutral of 0.5 with a 2x modulate was the first idea, but RGB 565 cannot hold 0.5: 16/31 left a 3% step at every decal's edge.
5. No fog in the decal pass. Under a multiply, black fog already on the wall stays right. A coloured fog (LEVELFALL's grey background) is brightened a little under a light.
6. Sprites take one colour each: ambient × (1 + the lights around them), each light in its own colour, the same sum a wall gets, worked out at load (`light_sprite_rgb`). A glowing flat is white.

The falloff pictures are 8 RGB 565 squares of 64, 64 KB on TMU0, one per band of h over the reach (outdoors the lamps' own, and four small cores, 8 KB more: The lamps in one pass). They are uploaded before the level's pictures, so the texture budget sees the room left, and only for a place with lights.
- **The plain pictures** (a dungeon's, a building's inside) have been white since 2026-11-25. A light's colour is its decal pass's tint, so one set of pictures serves a torch and a turquoise lamp alike, at no cost per pool.
  - A light that gives no colour (`Light.rgb` 0: every dungeon light, every town lamp) takes a torch's: red 1.0, green 0.8, blue 0.55, which the pictures carried before.
  - White, green keeps its sixth bit at full scale, so the black fill (below) finds colour one ring further out: the hold cuts 1604 decals where it cut 1593 (2124 through its walls, where it cut 2105), under 1% more, and that ring adds under 2% to a wall.
- **The lamps' pictures** (outdoors) keep the torch's colour inside their square (The lamps in one pass).

The falloff at distance d of reach R, with angle θ to the face: L = 1.5 (1 - d/R)² (0.35 + 0.65 cos θ), clipped at 1. The softened Lambert term keeps a torch on its own wall lighting the wall around it. The 1.5 gives a brighter core with the same reach; at 1 a host preview showed the pools too faint against the ambient.

## Black fill

A decal used to be the face cut to the square round the light's circle. Most of that square adds nothing: the falloff reaches zero at the reach, and well before it the light is under half a step of RGB 565 and the texel is black. 40% of every falloff picture is black texels (the square's corners, and the circle's outer ring), and the highest band's picture, a light that only just reaches the face, is black all over. Under `dst + dst * src` a black texel leaves the pixel as it was, but the Voodoo still reads and writes it, blended, and blended fill is what the lamp pass is made of.

So a decal is cut to where its picture has colour. `light_lit(band, lamp)` is how far from its middle a band's picture has any, as a fraction of its half side: found once by walking the falloff in from the edge (`lit_edge`), plus two texels (`LIT_MARGIN`: a texel's own half diagonal, and the one more bilinear filtering spreads a colour over). It is 0.93 for the low bands, less for the high ones, 0 for the highest. The face is cut to the octagon round that circle (`to_octagon`: the square, then its corners off), not the square: 5% over the circle where the square is 27%. A band with no colour lays no decal at all. The picture and its texture coordinates are as they were, across the full square, so every lit pixel is the same pixel: `check_light_pictures` finds no coloured texel past the cut.

What it saves, measured on the host as the decals' total area: Privateer's Hold 20.05 to 17.70 million units² (12%; a dungeon's decals are mostly small faces, already cut by their own edges) and 1667 decals to 1593 (2282 to 2105 with `lightshadow 0`); Daggerfall's 114 street lamps 135.9 to 108.3 million (20%), before the lamps' one pass below. A pool that lies whole on one face has 8 corners, not 4.

## The lamps in one pass

A street lamp is two layers deep: wall × (1 + x)², x the falloff times the lamp's colour (`LAMP_PASSES`, `docs/daylight.md`). It was drawn as two passes of the same decals with the same picture: every pool's fill twice, every polygon sent to the card twice.

(1 + x)² is 1 + (2x + x²), and 2x + x² is 1 or less wherever x is 0.414 or less, which is all of a pool but its hot middle. So outdoors the falloff pictures on the card are the lamp's (`light_texture_lamp`): a = min(1, 2x + x²), and one pass of the same decals is both layers. Where one pass's doubling is not enough, a second picture, the core (`light_texture_core`): b = (1 + x)² / (1 + a) − 1, zero outside the middle. It is 32 texels a side over the middle alone (`light_core(band)` of the pool's half side: 0.33 for the lowest band; the four highest bands have none), with a black border so its edge does not show, and it is laid by its own small decal: the face cut again to that square (`cut_face`, `Decal.variant` from `LIGHT_VARIANTS` up). Most faces a lamp reaches miss the square and get no core.

(1 + a)(1 + b) is (1 + x)² at full strength, to a step of the pictures' 5 bits. Dimmed by the tint t (dusk, the fade with distance, a flame), the two differ by x² (t − t²) at most: under 4% of the wall, smooth, and on the brighter side.

Daggerfall's middle, 25 chunks, 114 lamps, on the host: the pools' area 135.9 million units² twice, 271.9, becomes 108.3 once plus 16.5 of cores, 124.8: 54% less blended fill. Polygons sent: 4435 decals twice, 8870, become 5035 once. On the card: the lamp pictures replace the dungeon's (the same 64 KB), and four cores add 8 KB. `gfx_prepare` uploads by `Scene.outdoor` (`draw_light_upload`); a core decal met with the dungeon's pictures up is skipped.

A dungeon keeps its one pass of the plain picture: nothing there was drawn twice.

## Flicker

A flame's light wavers. The records do not say which lights are flames; the pictures do. In `TEXTURE.210` the torches, candles, braziers and fires are records of several frames, and the lanterns, chandeliers and lamp posts a single one (`docs/sprites.md`). So `world.c` (`flame_lights`) marks a dungeon light as flickering (`Light.flicker`) when the light flat nearest it, within 64 units, is a moving flame; a light with none near lights its room steadily. A town's lamp flickers when its own flat moves: braziers and fires do, the lantern posts do not. 36 of the hold's 71 lights flicker.

`light_flicker` gives a flame's brightness each frame, 179 to 255 of 255: value noise, a random level about ten times a second and a smooth step between, each light hashing its own index into the ticks, so no two flames move together. It is the tint of the light's decal pass, one register a light, so a flickering pool dims and brightens on its wall and floor. Two integer hashes and a blend a lit flame a frame, no float-to-int cast. Sprites keep their one colour from load and do not flicker. Daggerfall Unity flickers its dungeon and town lights by varying their range; this varies their strength, which is what a decal can change for nothing.

## A lamp's halo

A lit flat (`Flat.glow`: torches, candles, lamps, braziers) is drawn full bright, its picture as painted, and a lamp's pool is on the wall round it. That alone did not make the lamp itself look lit, the turquoise glass lamp least. So the nearest few lit flats the frame drew get a halo: a small disc of the light's colour added over the flat (`draw_halos` in `draw.c`, the numbers in `halo.h`).

- **Which.** The sprite pass notes each lit flat it draws, already culled by the view and the occlusion cells, so a lamp behind a wall gets none. It keeps the nearest `lampglow` of them (2 by default, 0..4) between 96 and 600 units from the eye (`HALO_NEAR`, `HALO_FAR`). Nearer, the pool on the wall is the mark and a disc would fill the screen; farther, it is a few pixels.
- **Its light.** The nearest light within 64 units of the flat's middle. A flat with none gets no halo: a lamp that gives no light is not lit. The slot keeps the light it found while the pick stays the same flat, so the lights are walked only when the pick changes.
- **How bright.** Indoors the light's own colour and strength (`light_tint`), outdoors the street lamps' flame by the hour (none by day), times the flame's flicker. It fades in from 96 to 160 units and out from 450 to 600.
- **How wide.** `lampglowsize` world units (32 by default, 8..64), but never more than 1.5 times the flat's larger side (`HALO_PER_FLAT`), so a candle's is small.
- **Drawn as** an octagon round the disc, facing the screen, after the sprites and before the water (`glide_halo`). It is added, dst + picture × tint: black adds nothing. Depth tested, no depth write, no fog: fog toward the sky's colour would add that colour, so the tint fades it by distance instead. It is pulled toward the eye by half its width, and shrunk to look the same, so the wall the lamp hangs on does not cut it while a wall in front still hides it.
- **Its picture** is the pools' lowest-band falloff (`HALO_VARIANT`): a hot middle and a soft skirt. It is on the card already: a halo costs no texture memory.

### The cost model

Nothing here is measured on the target. A halo's cost is its pixels: the card fills the whole octagon, its clear rim too.

- **On screen** a halo is about `size × 400 / distance` pixels across at 640 × 480 (`camera_focal`), and the octagon is 83% of that square. At the default 32 units: 14,700 pixels at 96 units (where it has faded to nothing), 8,300 at 128, 5,300 at 160 (full strength), 1,500 at 300, 400 at 600.
- **The card.** Two halos at the default are at most 29,000 pixels a frame, both at the near edge, and typically 2,000 to 11,000. At the Voodoo 1's 45 million pixels a second, that is 0.65 ms at worst and 0.05 to 0.25 ms typically. Blended pixels read the frame buffer; if the card runs them at half rate, double those.
- **Why not cheaper.** The pixels scale with the square of the width and with the count, which is why both are small and both are console switches. A stippled cutout instead of the add would not help: the SST-1 spends a clock on each pixel it tests, kept or not, and saves only the write. The octagon in place of the square saves 17%.
- **The 233.** Each lit flat drawn costs a distance and an insertion into a list of two. Each halo costs a view transform, eight corners and one Glide polygon. With the light walk only when the pick changes, that is some 40 µs a frame.
- **Settings to try on the card:** `lampglow 4` and `lampglowsize 64` cost up to eight times the default (a halo `HALO_PER_FLAT` caps, a candle's, stays small); `lampglow 0` turns it off. `prof` shows it in the sprites' stage.

## Switches

| Console | Default | Effect |
|---|---|---|
| `lights` | on | Off draws every place full bright, as before. |
| `ambient` | 112 | Brightness away from lights, 0..255. A lit wall goes to at most twice this. |
| `lightrange` | 3 | A light reaches this many times its radius, 1..8, as Daggerfall Unity's range of 3. A change cuts the decals again (`gfx_set_light_range`). |
| `lightshadow` | on | A light lays no decal on a face it cannot see (below). Off lights through floors and walls, as before. A change cuts the decals again (`gfx_set_light_shadow`). |
| `lightview` | 0 | The squares and rings above, for lights within this many units, up to 2048. 0 is off; 1 to 63, which hold nothing, turn it on at 512. |
| `lampglow` | 2 | Halos on the nearest this many lit flats, 0..4 (A lamp's halo). 0 is none. |
| `lampglowsize` | 32 | A halo's width in world units, 8..64. Its pixels grow with its square. |

`stats` adds how many lights lit something on screen and how many decals were drawn.

## Line of sight

A decal is cut only where the light can see it: the line from the light to the decal's middle, or to one of four of its corners drawn a fifth of the way in, must not pass through a model on the way (`seen`, `light_reaches`). Without it a light reached through anything inside its reach. A house's ceiling lamps, three storeys of them 129 units apart, each lit all three floors: the alchemist in Daggerfall's `CUSTAA01.RMB` (building 10) cut 2771 decals from 9 lamps and drew 17 fps in LEVELFALL, against 52 with `lights 0`. Seeing only its own storey, it cuts 509. The hold's 71 lights went from 2282 to 1667, the ones that lit the next room through a wall; the Ashwing farmhouse from 1053 to 268.

`light_build` counts the decals, allocates them, then cuts them. The count skips the rays (`seen` runs only when filling), so it is an upper bound (the castle counts 7710 for its 5238) and the rays, three quarters of the cut, are cast once: before, the count cast them too, and the castle's lights were 0.9 s of its load on the 233 (the host's time ×40), 0.57 s now, the same decals.

A shadow ray only asks whether anything is in the way, so it stops at the first triangle it meets (`instance_ray_any`), where `instance_ray` looks on for the nearest: a fifth fewer triangle tests over hostcheck's cuts, the same decals. The test runs once, at load, against the models the light reaches (the ones whose box is within its reach, `g_near`), with their triangles from both sides (`instance_ray`, the use key's test). A model that moves does not shade: it is not in that list. A face partly behind something keeps its whole decal when any one of the five lines is clear. Sprites and moving models still take their colour from every light in reach, through walls (`light_point`).


## Cost

At load, in the castle at the default range: 278 lights, 8285 decals of 32358 corners, about 1 MB, cut in about 5 ms on the host. The hold: 71 lights, 2379 decals, 300 KB. At range 2: 4595 decals. The decals live on the level's heap: a `Decal` is 52 bytes and a corner 20. A second build in the same place reuses them; a build after a temp heap ended allocates again (`mem_epoch`, `docs/memory.md`).

Per frame, in the castle at far 1400 (host count, default range):

| View | Lights through the cull | Their decals | Drawn |
|---|---|---|---|
| Corridor | 6 | 196 | 26 |
| Door | 2 | 98 | 14 |
| Stair hall | 13 | 367 | 80 |
| Vault hall | 15 | 342 | 20 |
| Thrones | 2 | 94 | 24 |
| Storeroom | 10 | 699 | 35 |

Testing each decal on its own is what keeps the drawn count low: a visible light's decals are mostly behind the camera, off the glass, or behind a wall. The pass costs its tests, those polygons, and fill only where light lands. None of this is measured on the 233 yet. The counts above are from before the decals were cut to their pictures' colour (Black fill): the hold's decals are 4% fewer now.

## The eye's light

`gfx_eye_light()` gives a game the light at the camera, for its first-person pictures (GFALL tints the hand and the weapon by it, through their palette: `docs/pictures.md`, A new palette). It is 0xRRGGBB, white for unlit: the colour a sprite standing at the eye was drawn with last frame.
- **The formula is the sprites'.** Indoors, the ambient raised by the lights round it (`light_point_rgb`, as `light_sprite_rgb`). Outdoors, the daylight's sprite colour raised by the lit lamps (`light_point_over`, as `light_sprite_over`). Both share the sums `raised` and `raised_over` with the sprites, so the two cannot drift apart, and hostcheck holds a point to a sprite standing there.
- **Worked out once a world frame** in `draw_frame`, beside the sprites' daylight colour: one walk over every light of the scene, a distance test each and a falloff for those in reach (`light_point`). No shadow test, as for any sprite, so a torch through a wall counts. About 20 µs at 300 lights on the 233, unmeasured.
- **Eased** over `LIGHT_EYE_EASE` (0.2 s) of real time (`light_ease_rgb`), so walking past a light is smooth. It does not flicker, as sprites do not, so a torch does not strobe the hand. A new place starts it afresh (`draw_prepare`): no ease from the last place's light.
- **White** in a screen frame (`gfx_frame(cam, 0)`), where it keeps its world value for the return, and wherever nothing is lit: lights off, a place with no lights, outdoors with the lamps out and no daylight.

## A streamed world

`light_stream_begin` puts `light.c` in stream mode for a stream's scene (`docs/streaming.md`, Lights): each light's decals in a heap of its slot's, freed with the chunk; `light_corners_of(i)` is the corner array light i's decals index (`light_corners()` is 0 then), and `draw_lights` takes it per light. A light with no decals is skipped before anything else in the pass, as most of a stream's 1936 are. The cutting is queued when a chunk comes or goes and done under a budget by `light_stream_service`; a lamp's neighbours' pools are cut again when a chunk arrives or leaves beside them, and the result is the same as cutting all at once (tested). The rebase moves every decal, its box and its plane (`light_stream_shift`). An outdoor stream's lamp casts no shadow (`seen` passes everything): the rays were 97% of the cut. Daggerfall's middle, 25 chunks: 114 lamps, 4435 decals. A dungeon's stream (not outdoor) keeps the rays, so a torch does not light the next corridor through its wall. Its cut goes a face at a time across the service's calls, given up and queued again when a slot drops or the origin moves. Frames draw between those calls, so `g_count[i]` is only ever decals stored and ready to draw: it is 0 from `cut_start` until `cut_finish` publishes them, and the cut in progress counts by `g_ndecal` in the scratch. `draw_lights` walks what `light_box` and `light_decals` report with no further check, so a count raised during the cut is a null read. A light being cut again therefore shows no pool until its cut is done. Privateer's Hold by block cuts the same 1604 decals as loaded whole (`docs/streaming.md`, Dungeons).

## Not done

- No player light (a carried torch), no light from windows outdoors at night. A carried torch is investigated in `docs/torch.md`: not by decals, which would have to be cut and drawn again every frame, but in the fog table, the models' ambient raised near the eye and the table taking it back to today's past the torch's reach, for tens of microseconds a frame.
- Models are not lit by distance from the camera; only the place's lights and the ambient.
- The first two fields of a light record are not understood. Neither says which lights flicker.
